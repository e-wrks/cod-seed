#!/bin/bash
# Build only in the private source directory produced by prepare.sh.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
stage=$(realpath "$here/../../..")
cd "${1:?private source directory}"
test -f preserve && test -d seed && test -d booter
sdk=$stage/.deps/llvm
previous=$stage/build
out=$PWD/build
mkdir -p "$out"/{bin,lib}
export TMPDIR=$out
ln -sfn "$PWD/booter/library" "$out/lib/cod"
ln -sfn "$sdk/bin/clang" "$out/bin/"
ln -sf "$previous/lib/libcod-runtime.a" "$out/lib/"
# Compile the private emitter from the assembled shared sources. Replace
# the archive by rename so even a previous build's symlink is safe.
for name in cod_llvm_commands cod_llvm_object; do
    "$sdk/bin/clang" -std=c11 -O1 -Wall -Wextra -Werror -pedantic-errors \
        -Ibooter/shared -Ibooter/shared/include -I"$sdk/include" \
        -c "booter/shared/native/llvm/$name.c" -o "$out/$name.o"
done
"$sdk/bin/llvm-ar" rcs "$out/bridge.a" "$out"/cod_llvm_{commands,object}.o
mv -f "$out/bridge.a" "$out/lib/libcod-llvm.a"
flags=(-L"$sdk/lib" -Wl,-rpath,"$sdk/lib")
z=$out/bin/cod-seed
"$sdk/bin/clang++" -std=c++20 -O0 -Iseed/shared -Iseed/shared/include -I"$sdk/include" seed/main.cc \
        "${flags[@]}" -lclang-cpp -lLLVM-23 -o "$z"
"$z" --translate "$PWD/booter/cod/__main__.cod" --emit-c-provider "$out" --emit-llvm "$out/driver.ll"
cmp "$previous/first/cod_providers.h" "$out/cod_providers.h"
cmp "$previous/first/cod_providers.c" "$out/cod_providers.c"
"$sdk/bin/clang" -std=c11 -I"$out" -Ibooter/shared/include -Ibooter/shared -Ibooter/native \
    -c booter/native/command_diagnostics.c -o "$out/command_diagnostics.o"
"$sdk/bin/clang" -O0 -c "$out/driver.ll" -o "$out/driver.o"
"$sdk/bin/clang" "$out/driver.o" "$previous/first/cod_providers.o" "$out/command_diagnostics.o" \
    "$previous"/native/{catalog_provider,command_process,diagnostic_provider,directory_provider,llvm_provider,path_provider,provider_layout,provider_output,source_provider,source_use_provider}.o \
    "$out"/lib/{libcod-runtime.a,libcod-llvm.a} "${flags[@]}" -lLLVM-23 -o "$out/bin/cod-booter"
