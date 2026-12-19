#!/usr/bin/env bash
# Pass the archived papers/examples/grammar-authoring directory.
set -euo pipefail
controls=$(realpath "${1:?pass the paper grammar-authoring directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
stage=$(mktemp -d "${TMPDIR:-/tmp}/operators.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
mkdir -p "$stage/workloads/level-3/input" "$stage/bin" "$stage/lib"
ln -s "$PWD/booter" "$stage/booter"
bash "$here/../parser-backtracking/stage.sh" "$stage" "${3:-build/checked/bin/cod-booter}"
src=$stage/workloads/level-3/input
# The installed regression compiler predates the declaration introducer.
sed 's/∀\[/where [/g' "$here/Reader.cod" > "$src/Reader.cod"
build() {
    local version=$1
    "$stage/bin/cod-booter" --check-declarations "$src/Reader.cod"
    "$stage/bin/cod-booter" --emit-c-provider "$src/Reader.cod" "$stage"
    test -s "$stage/cod_providers.c" && test -s "$stage/cod_providers.h"
    rm "$stage"/cod_providers.{h,c}
    "$stage/bin/cod-booter" "$src/Reader.cod" "$stage/$version.o"
    "$stage/bin/clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/$version.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/$version.bin"
    printf '#!/usr/bin/env bash\nexec python3 %q %q "$@"\n' "$here/render.py" "$stage/$version.bin" > "$stage/$version"
    chmod +x "$stage/$version"
}
edits=$here
recovery=
if [[ ${2:-} == --shared || ${2:-} == --labelled || ${2:-} == --whole ]]; then
    edits=$here/../reader-adapters
    build original
    "$stage/original" "$edits/recovery.input" > "$stage/cod"
    diff -u "$edits/recovery.expected" "$stage/cod"
    ghc -v0 -Wall -Werror -O0 -package megaparsec-9.8.3 -outputdir "$stage" \
        "$controls/Operators.hs" -o "$stage/reference"
    "$stage/reference" "$edits/recovery.input" > "$stage/hs"
    diff -u "$edits/recovery.hs.expected" "$stage/hs"
    recovery=$edits
    if [[ ${2:-} == --whole ]]; then edits=$edits/whole; fi
    cp "$edits/Tokens.cod" "$src/"
    patch -s -d "$src" -p1 --fuzz=0 < "$edits/operators.diff"
    if [[ ${2:-} == --whole ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$edits/nested.diff"
    elif [[ ${2:-} == --labelled ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$edits/trials/labelled.diff"
    fi
fi
build before
sed 's/∀\[/where [/g' "$edits/inherit.diff" | patch -s -d "$src" -p1 --fuzz=0
build after
bash "$controls/compare.sh" "$stage/before" "$stage/after"
for version in before after; do
    if [[ -n ${recovery:-} ]]; then
        "$stage/$version" "$recovery/recovery.input" > "$stage/cod"
        diff -u "$recovery/recovery.expected" "$stage/cod"
    fi
    "$stage/$version" "$here/ties.input" > "$stage/ties"
    diff -u "$here/ties.expected" "$stage/ties"
done
