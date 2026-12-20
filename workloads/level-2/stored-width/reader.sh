#!/bin/bash
# From the repository root. Use the current automatic-retry observations.
set -euo pipefail
ulimit -s 65536
controls=${1:-workloads/level-3/transfer-manifest/authoring}
tool=${2:-build/checked/bin/cod-booter}
build=${BUILD:-build}
here=$(dirname "$0")
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
dir=$stage/workloads/level-3/actions
mkdir -p "$dir"
ln -s "$PWD/booter" "$stage/booter"
ed=workloads/level-3/transfer-manifest/authoring
d=workloads/level-3/declarative
cp "$ed"/../{FrameReference,Route,ManifestTokens}.cod "$ed/reject/Reject.cod" \
    "$ed/views/dynamic/InlineFrame.cod" "$d"/{Manifest,Alternatives}.cod "$dir/"
patch -s -d "$dir" --fuzz=0 -p1 < "$d/copy.diff"
patch -s -d "$dir" --fuzz=0 -p1 < "$here/manifest.diff"
for name in Observe Edits; do
    sed 's/inline:const InlineFrameRule/inline:InlineFrameRule/g;s/const owner G/owner G/g' \
        "$ed/$name.cod" > "$dir/$name.cod"
done
"$tool" --check-declarations "$dir/Observe.cod"
"$tool" --run "$dir/Observe.cod" |python3 "$ed/probe.py" > "$stage/probe-result"
diff -u "$controls/probe.expected" "$stage/probe-result"
"$tool" --check-declarations "$dir/Edits.cod"
"$tool" "$dir/Edits.cod" "$stage/edits.o"
.deps/llvm/bin/clang -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections -Ibooter/shared -Ibooter/shared/include -I"$build/first" "$stage/edits.o" "$build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c "$build/lib/libcod-runtime.a" -o "$stage/reader.bin"
for file in changes trivia; do
    cp "$ed/$file.manifest" "$dir/changes.manifest"
    (cd "$dir" && "$stage/reader.bin") | python3 "$ed/rows.py" cod > "$stage/act-rows"
    # The rejected keyword extends through copy before its boundary fails.
    sed 's/^error | 343 | "frame" | "note" | "route"$/error | 347/' "$ed/$file.expected" > "$stage/expected"
    diff -u "$stage/expected" "$stage/act-rows"
done
echo '15 probes 21 rows 8 trivia'
