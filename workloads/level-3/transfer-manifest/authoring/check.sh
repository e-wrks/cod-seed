#!/usr/bin/env bash
# Apply the edits outside the checkout. The original three-branch driver
# continues to test its own vocabulary and expected sets.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../../.."
repo=$PWD
stage=$(mktemp -d "${TMPDIR:-/tmp}/manifest-edits.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
mkdir -p "$stage/workloads/level-3" "$stage/bin" "$stage/lib"
ln -s "$repo/booter" "$stage/booter"
ln -s "$repo/booter/library" "$stage/lib/cod"
ln -s "$repo/.deps/llvm/bin/clang" "$stage/bin/clang"
cp build/checked/bin/cod-booter "$stage/bin/"
git archive 119ffe1 booter/library | tar -xC "$stage/lib" --strip-components=1
for mode in candidate baseline; do
    src=$stage/workloads/level-3/$mode
    mkdir "$src"
    cp "$here"/../{*.cod,Reference.hs} "$here"/{Edits.cod,changes.manifest} "$src/"
    patch -s -d "$src" -p1 --fuzz=0 < "$here/limits.diff"
    prefix=
    if [[ $mode == baseline ]]; then
        ln -sfn "$stage/lib/library" "$stage/lib/cod"
        prefix=baseline-
        patch -s -d "$src" -p1 --fuzz=0 < "$here/baseline-limits.diff"
    fi
    for edit in limits copy reorder; do
        if [[ $edit != limits ]]; then
            patch -s -d "$src" -p1 --fuzz=0 < "$here/$prefix$edit.diff"
        fi
        if [[ $edit == limits ]]; then
            head -15 "$here/changes.manifest" > "$src/changes.manifest"
            head -15 "$here/changes.expected" > "$stage/expected"
        else
            cp "$here/changes.manifest" "$src/"
            cp "$here/changes.expected" "$stage/expected"
        fi
        if [[ $mode == candidate ]]; then
            ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/$edit" "$src/Reference.hs" -o "$stage/reference"
            "$stage/reference" "$src/changes.manifest" | python3 "$here/rows.py" hs > "$stage/hs.rows"
            diff -u "$stage/expected" "$stage/hs.rows"
            "$stage/reference" "$here/trivia.manifest" | python3 "$here/rows.py" hs > "$stage/hs.rows"
            diff -u "$here/trivia.expected" "$stage/hs.rows"
        else
            cmp "$stage/$edit.hs" "$src/Reference.hs"
        fi
        cp "$src/Reference.hs" "$stage/$edit.hs"
        "$stage/bin/cod-booter" --check-declarations "$src/Edits.cod"
        "$stage/bin/cod-booter" "$src/Edits.cod" "$stage/edits.o"
        "$stage/bin/clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
            -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
            "$stage/edits.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
            build/lib/libcod-runtime.a -o "$stage/edits"
        (cd "$src" && "$stage/edits") | python3 "$here/rows.py" cod > "$stage/cod.rows"
        diff -u "$stage/expected" "$stage/cod.rows"
        cp "$here/trivia.manifest" "$src/changes.manifest"
        (cd "$src" && "$stage/edits") | python3 "$here/rows.py" cod > "$stage/cod.rows"
        diff -u "$here/trivia.expected" "$stage/cod.rows"
        echo "$mode $edit matched $(wc -l < "$stage/expected") statements and 8 trivia cases"
    done
done
