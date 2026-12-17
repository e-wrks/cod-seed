#!/bin/bash
set -euo pipefail
src=$(dirname "$(realpath "$0")")
base=$(realpath "$1")
sdk=$(realpath .deps/llvm)
runtime=$(realpath build/lib/libcod-runtime.a)
mkdir -p "$base/booter/choice" "$base/build/choice"
cp "$src/__main__.cod" "$base/booter/choice/"
cd "$base/build/choice"
"$base/build/bin/cod-seed" --translate "$base/booter/choice/__main__.cod" --emit-c-provider "$PWD" --emit-llvm "$PWD/check.ll"
"$sdk/bin/clang" -O0 -I. -std=c11 -c cod_providers.c "$src/io.c"
"$sdk/bin/clang" -O0 check.ll cod_providers.o io.o "$runtime" -o check
