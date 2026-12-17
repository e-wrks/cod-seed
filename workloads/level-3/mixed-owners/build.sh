#!/bin/bash
# Run serially after building the supported migration. An optional prior seed
# must have been built from these same private seed and library inputs.
set -euo pipefail
ulimit -s 65536
stage=$(realpath "${1:?supported stage}")
cd "${2:?private sources}"
sdk=$stage/.deps/llvm
previous=$stage/build
out=$PWD/build
mkdir -p "$out"/{bin,lib}
export TMPDIR=$out
ln -sfn "$PWD/booter/library" "$out/lib/cod"
ln -sfn "$sdk/bin/clang" "$out/bin/"
ln -sf "$previous"/lib/{libcod-llvm.a,libcod-runtime.a} "$out/lib/"
flags=(-L"$sdk/lib" -Wl,-rpath,"$sdk/lib")
z=${3:-$out/bin/cod-seed}
if [[ $# == 2 ]]; then
    "$sdk/bin/clang++" -std=c++20 -O0 -Iseed/shared -Iseed/shared/include -I"$sdk/include" seed/main.cc \
        "${flags[@]}" -lclang-cpp -lLLVM-23 -o "$z"
fi
"$z" --translate "$PWD/booter/cod/__main__.cod" --emit-c-provider "$out" --emit-llvm "$out/driver.ll"
cmp "$previous/first/cod_providers.h" "$out/cod_providers.h"
cmp "$previous/first/cod_providers.c" "$out/cod_providers.c"
"$sdk/bin/clang" -std=c11 -I"$out" -Ibooter/shared/include -Ibooter/shared -Ibooter/native \
    -c booter/native/command_diagnostics.c -o "$out/command_diagnostics.o"
"$sdk/bin/clang" -O0 -c "$out/driver.ll" -o "$out/driver.o"
"$sdk/bin/clang" "$out/driver.o" "$previous/first/cod_providers.o" "$out/command_diagnostics.o" \
    "$previous"/native/{catalog_provider,command_process,diagnostic_provider,directory_provider,llvm_provider,path_provider,provider_layout,provider_output,source_provider,source_use_provider}.o \
    "$out"/lib/{libcod-runtime.a,libcod-llvm.a} "${flags[@]}" -lLLVM-23 -o "$out/bin/cod-booter"
