#!/bin/bash
set -euo pipefail
here=$(realpath "$(dirname "$0")")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
for src in UnitField CheckPure; do
    cp "$here/native/$src.cod" "$tmp/Before.cod"
    sed '/^using symbol/i using "pcl" fresh_run' "$tmp/Before.cod" > "$tmp/After.cod"
    for tool in build/bin/cod-booter build/checked/bin/cod-booter "${1:?private booter}"; do
        for name in Before After; do
            "$tool" --check-declarations "$tmp/$name.cod"
            "$tool" --emit-c-provider "$tmp/$name.cod" "$tmp"
            test "$("$tool" --run "$tmp/$name.cod")" = 7
        done
        echo "$tool $src 7/7"
    done
done
