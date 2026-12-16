#!/bin/bash
# Compare only the two traced clients on the same experimental compiler.
set -euo pipefail
ulimit -s 65536
tool=$(realpath "${1:?private booter}")
here=$(realpath "$(dirname "$0")")
lib=$(dirname "$(dirname "$tool")")/lib
w=$(mktemp -d)
trap 'rm -r -- "$w"' EXIT
mkdir -p "$w/bin" "$w/lib/cod/monad"
cp "$tool" "$w/bin/cod-booter"
ln -s "$(dirname "$tool")"/clang "$w/bin/"
ln -s "$lib"/*.a "$w/lib/"
for path in "$lib"/cod/*; do
    if [[ ${path##*/} != monad ]]; then ln -s "$path" "$w/lib/cod/"; fi
done
# More successive fresh sessions than the original manifest run. Preserve
# depth, owner pairing and the observer's request and alignment accounting.
sed 's/arrivals >= 5/arrivals >= 100/' "$here/../declarative/observe_storage.c" > "$w/watch.c"
inc=$PWD/booter/shared
cd "$w"
for sample in previous current; do
    if [[ $sample == previous ]]; then
        python3 "$here/../action-capabilities/native/materialize.py" "$w"
    else
        python3 "$here/closed.py" "$w"
    fi
    echo "$sample"
    wc -l lib/cod/monad/__modu__.cod Relay.cod Use.cod
    bin/cod-booter Use.cod "$sample.o"
    bin/clang "$sample.o" watch.c -I"$inc" -I"$inc/include" lib/libcod-runtime.a \
        -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve -o observe
    ./observe >"$sample.trace" 2>"$sample.requests"
    test "$(xargs < "$sample.trace")" = '10 20 30 10 10 20 20 30 10 10 30 10 20 30 10'
    wc -c "$sample.o"
    sort "$sample.requests" | uniq -c
done
cmp previous.trace current.trace
cmp previous.requests current.requests
