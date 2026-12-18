#!/bin/bash
set -euo pipefail
src=$(dirname "$(realpath "$0")")
base=$(realpath "$1")
sdk=$(realpath .deps/llvm)
runtime=$(realpath build/lib/libcod-runtime.a)
mkdir -p "$base/booter/receipts" "$base/build/receipts"
support="$src/../../singleton-choice/checker"
{ sed '/^data Header /,$d' "$support/__main__.cod"; sed -n '/^proc later(/,/^}/p' "$support/__main__.cod"; cat "$src/body.cod"; } > "$base/booter/receipts/__main__.cod"
cd "$base/build/receipts"
"$base/build/bin/cod-seed" --translate "$base/booter/receipts/__main__.cod" --emit-c-provider "$PWD" --emit-llvm "$PWD/check.ll"
"$sdk/bin/clang" -O0 -I. -std=c11 -c cod_providers.c "$support/io.c"
"$sdk/bin/clang" -O0 check.ll cod_providers.o io.o "$runtime" -o check
