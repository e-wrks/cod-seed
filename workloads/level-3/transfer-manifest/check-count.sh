#!/usr/bin/env bash
# Run with the installed booter and source-driver.a from the README.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../..")
archive=$(realpath "${1:?path to source-driver.a}")
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR="$stage"
bash "$here/../parser-backtracking/stage.sh" "$stage"
booter=$stage/bin/cod-booter
export PCL_WORKLOAD_CLANG="$repo/.deps/llvm/bin/clang"
ulimit -s 65536
cd "$stage"
cat > link <<'SH'
#!/bin/sh
exec "$PCL_WORKLOAD_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections "$@"
SH
chmod +x link
export CC="$stage/link"
mkdir -p workloads/level-3/count
ln -s "$repo/booter" booter
cp "$here"/*.cod "$here"/*.manifest workloads/level-3/count/
(
    cd workloads/level-3/count
    # The grammar now reaches the primitive through the public line rule.
    # Copy that rule verbatim before substituting the read in both callers.
    sed -i 's/label, line_bytes_after,/label, ParseOutcome, try_line_past,/' InlineFrame.cod
    sed -n '/^export proc line_bytes_after(/,/^}/p' "$repo/booter/library/pcl/ByteStream.cod" >> InlineFrame.cod
    for src in CheckCountedBytes InlineFrame; do
        grep -q 'take_bounded_bytes(' "$src.cod"
        sed -i -e '1i using "./RepeatedBytes.cod" repeated_bytes;' \
            -e 's/take_bounded_bytes, //;s/take_bounded_bytes,$//;s/take_bounded_bytes(/repeated_bytes(/g' "$src.cod"
    done
    for src in CheckCountedBytes IndexedManifest; do
        "$booter" --check-declarations "$src.cod"
        "$booter" --run "$src.cod" "$archive" > result
        if [[ $src == CheckCountedBytes ]]; then
            [[ $(paste -sd/ result) == 1/1 ]]
        else
            [[ $(paste -sd/ result) == 123201423601/14395455/22/526/25/6/16/17/5473/19/1/37/1919/1/31/15/5213147/13/14/14 ]]
        fi
    done
)
"$booter" "$here/CheckByteCount.cod" count.o
"$PCL_WORKLOAD_CLANG" -O1 -Wl,--wrap=printf -Wl,--gc-sections count.o "$here/observe_count.c" \
    "$repo/build/lib/libcod-runtime.a" -o count
echo direct_ns,repeated_ns,repeated_again_ns,direct_again_ns
for sample in {1..5}; do ./count; done
