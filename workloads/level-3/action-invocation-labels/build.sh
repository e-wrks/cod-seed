#!/bin/bash
# Run from the primary root. Reuse only the previous private sources and seed.
set -euo pipefail
ulimit -s 65536
root=$PWD
trial=$(realpath "$(dirname "$0")")
prior=$(realpath "${1:?integer-zero build directory}")
w=$(realpath -m "${2:?new private directory}")
variant=${3:-compiler}
case "$variant" in compiler|scope-only) ;; *) exit 2 ;; esac
d=$w/source
c=$d/booter/cod
sdk=$PWD/.deps/llvm
z=$prior/build/bin/cod-seed
out=$w/build
mkdir "$w"
export TMPDIR=$w
cp -R "$prior/source" "$d"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$trial/$variant.patch"
mkdir -p "$out"/{bin,lib}
ln -s "$d/booter/library" "$out/lib/cod"
ln -sf "$sdk/bin/clang" "$out/bin/"
ln -sf "$root/build/lib/"{libcod-llvm.a,libcod-runtime.a} "$out/lib/"
"$z" --translate "$c/__main__.cod" --emit-c-provider "$out" --emit-llvm "$out/driver.ll"
cmp build/first/cod_providers.h "$out/cod_providers.h"
cmp build/first/cod_providers.c "$out/cod_providers.c"
"$sdk/bin/clang" -std=c11 -I"$out" -I"$d/booter/shared/include" -I"$d/booter/shared" -I"$d/booter/native" \
    -c "$d/booter/native/command_diagnostics.c" -o "$out/command_diagnostics.o"
"$sdk/bin/clang" -O0 -c "$out/driver.ll" -o "$out/driver.o"
"$sdk/bin/clang" "$out/driver.o" \
    build/first/cod_providers.o \
    build/native/catalog_provider.o \
    "$out/command_diagnostics.o" \
    build/native/command_process.o \
    build/native/diagnostic_provider.o \
    build/native/directory_provider.o \
    build/native/llvm_provider.o \
    build/native/path_provider.o \
    build/native/provider_layout.o \
    build/native/provider_output.o \
    build/native/source_provider.o \
    build/native/source_use_provider.o \
    build/lib/libcod-runtime.a \
    "$out/lib/libcod-llvm.a" -L"$PWD/.deps/llvm/lib" -Wl,-rpath,"$PWD/.deps/llvm/lib" -lLLVM-23 -o "$out/bin/cod-booter"
