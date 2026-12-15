#!/usr/bin/env bash
# Use a built checkout on Linux. See README for the meaning of each sample.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../..")
work=workloads/level-3/fixity-expressions
mode=${1:?current, reader, handwritten, recursive, ordinary, transfer or megaparsec}
shift
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR="$stage"
cd "$stage"
iterations=${REPEATS:-1}
[[ $iterations =~ ^[1-9][0-9]*$ ]]
(( $# )) || set -- 8 32 64

if [[ $mode == megaparsec ]]; then
    # Keep the exact grammar. Expose its types to the separate observer.
    sed 's/^module Main (main) where/module Main where/' "$here/Reference.hs" > Main.hs
    ghc -O2 -Wall -Werror -rtsopts -outputdir . -main-is Depth.main -package megaparsec-9.8.3 \
        -package parser-combinators-1.3.0 "$here/Depth.hs" Main.hs -o depth >&2
    echo 'shape,n,iterations,verified_ns,allocated_bytes,read_ns,grammar_whnf_ns,live_at_gc_B,rts_peak_B,rss_peak_KiB,launch_ns,executable_B'
else
    clang="$repo/.deps/llvm/bin/clang"
    booter="$repo/build/checked/bin/cod-booter"
    mkdir -p "$work"
    ln -s "$repo/booter" booter
    case $mode in
        reader)
            cp "$here"/*.cod "$work/"
            cp "$here"/reader/*.cod "$work/" ;;
        handwritten)
            cp "$here"/*.cod "$work/"
            sed -i 's@CostParser.cod" formula@FixedFormula.cod" formula@' "$work/CostFile.cod" ;;
        current) cp "${PCL_CLIENT:-$here}"/*.cod "$work/"
                 booter=${PCL_COMPILER:-$booter} ;;
        recursive|ordinary|transfer)
            base=e4e5134c5b13e5a0a2d4079be877919e70b5e7c3
            git -C "$repo" archive "$base" "$work" | tar -x
            mkdir -p bin lib/cod
            cp "$booter" bin/
            ln -s "$clang" bin/
            for file in "$repo"/build/checked/lib/cod/*; do
                if [[ ${file##*/} != pcl ]]; then ln -s "$file" lib/cod/; fi
            done
            git -C "$repo" archive "$base" booter/library/pcl | tar -x -C lib/cod --strip-components=2
            python3 "$here/../pinned-clauses.py" "$work" lib/cod/pcl
            booter="$stage/bin/cod-booter" ;;
        *) exit 2 ;;
    esac
    sed "s/val iterations <- 1:UInt64/val iterations <- $iterations:UInt64/" "$here/Depth.cod" > "$work/Depth.cod"
    if [[ $mode == ordinary || $mode == transfer ]]; then
        prefix=''
        if [[ $mode == transfer ]]; then prefix='effect return '; fi
        sed -i -e "1i proc descend(here parser() -> void) -> void { ${prefix}parser() }" \
            -e '/^    read_expression(.*false/s/    read_expression(\(.*\))/    descend(() => {{ read_expression(\1) }})/' \
            "$work/CostParser.cod"
        grep -q 'descend(()' "$work/CostParser.cod"
        # Select the same internal calling convention in both programs.
        sed -i '/^behave @print/i proc end_marker() -> void {}\nproc mark() -> void { effect return end_marker() }\nmark();' "$work/Depth.cod"
    fi
    (ulimit -s 65536; "$booter" "$work/Depth.cod" depth.o)
    "$clang" -O1 -Wl,--gc-sections -Wl,--wrap=cod_lang_region_reserve -Wl,--wrap=printf \
        -Wl,--wrap=cod_lang_graph_region_acquire -Wl,--wrap=cod_lang_region_release \
        -ffunction-sections -fdata-sections -Ibooter/shared -Ibooter/shared/include -I"$repo/build/first" \
        depth.o "$here/observe_depth.c" "$repo/build/first/cod_providers.c" \
        booter/native/{path,source,source_use}_provider.c "$repo/build/lib/libcod-runtime.a" -o depth
    if [[ $mode == reader ]]; then printf 'entry,'; fi
    echo 'shape,n,sampled_span_B,requests,requested_B,P_used_B,N_used_B,grammar_ns,iterations,parse_ns,verified_ns,load_index_ns,G_used_B,G_capacity_B,P_capacity_B,N_capacity_B,rss_peak_KiB,launch_ns,executable_B'
fi
ulimit -s "${STACK_KIB:-65536}"
# A fresh process per input. The parent samples wall time outside exec.
cat > launch.py <<'PYTHON'
import os
import subprocess
import sys
import time

started = time.monotonic_ns()
output = subprocess.check_output(sys.argv[1:], text=True).strip()
elapsed = time.monotonic_ns() - started
print(output, elapsed, os.stat(sys.argv[1]).st_size, sep=",")
PYTHON
measure() {
    if [[ $mode == megaparsec ]]; then
        python3 launch.py ./depth "$iterations" +RTS -T "-K${GHC_STACK:-256m}"
    else
        python3 launch.py ./depth
    fi
}
# Exercise mixed precedences in a separate process before collecting rows.
echo 'cost m = f(g(x))+a+b^c^d' > depth.cost
if [[ $mode == reader ]]; then
    for entry in E S; do
        sed "s/^E/$entry/" "$here/reader/cost.graph" >cost.graph
        measure >/dev/null
    done
else
    measure >/dev/null
fi
for n in "$@"; do
    [[ $n =~ ^[1-9][0-9]*$ ]]
    for shape in calls groups arguments left powers recovery; do
        python3 - "$shape" "$n" > depth.cost <<'PY'
import sys
shape, n = sys.argv[1], int(sys.argv[2])
expr = {
    "calls": "f(" * n + "x" + ")" * n,
    "groups": "(" * n + "x" + ")" * n,
    "arguments": "f(" + "x," * n + "x)",
    "left": "x+" * n + "x",
    "powers": "x^" * n + "x",
    "recovery": "f(" * n + "x" + ")" * (n - 1) + "\ncost b = y",
}[shape]
print("cost " + shape[0] + " = " + expr)
PY
        if [[ $mode == reader ]]; then
            for entry in E S; do
                sed "s/^E/$entry/" "$here/reader/cost.graph" >cost.graph
                sample=$(measure)
                printf '%s,%s,%s,%s\n' "$entry" "$shape" "$n" "$sample"
            done
        else
            sample=$(measure)
            printf '%s,%s,%s\n' "$shape" "$n" "$sample"
        fi
    done
done
