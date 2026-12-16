#!/bin/bash
# A separate library root per trial. Never write through a shared module.
set -eu
ulimit -s 65536
orig=$(realpath "${1:?private compiler}")
prefix=$(realpath -m "${2:?new temporary prefix}")
mkdir "$prefix"
mkdir -p "$prefix/bin" "$prefix/lib/cod/monad"
cp "$orig" "$prefix/bin/cod-booter"
ln -s "$(dirname "$orig")/clang" "$prefix/bin/clang"
lib=$(dirname "$orig")/../lib
ln -s "$lib"/libcod-*.a "$prefix/lib/"
for part in "$lib"/cod/*; do
    if [[ $(basename "$part") != monad ]]; then ln -s "$part" "$prefix/lib/cod/"; fi
done
ln -s "$PWD/booter" "$prefix/booter"
