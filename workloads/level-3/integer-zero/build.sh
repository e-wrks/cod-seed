#!/bin/bash
# One private build lane. Run from the primary root with the 1259b0c SDK.
set -euo pipefail
ulimit -s 65536
trial=$(realpath "$(dirname "$0")")
parent=$trial/../action-invocation-and-dispatch
scoped=$trial/../scoped-unification
n=$trial/../action-syntax-and-pcl
root=$PWD
w=$(realpath -m "${1:?new private directory}")
d=$w/source
c=$d/booter/cod
sdk=$root/.deps/llvm
z=$w/build/bin/cod-seed
mkdir "$w"
mkdir -p "$d" "$w"/build/{bin,lib}
export TMPDIR=$w
git archive 28ee9ae91f1a562b86a6fd8dea0239589f4445e0 seed booter | tar -xC "$d"
for part in action-receivers/trial capability-selection action-capabilities action-contracts \
            native-action-bind generic-action-architecture fused-action-evidence; do
    patch -s -d "$d" --batch --fuzz=0 -p1 < "$n/../$part/compiler.patch"
done
for part in seed compiler library; do
    patch -s -d "$d" --batch --fuzz=0 -p1 < "$n/$part.patch"
done
cp "$n"/pcl/{Alternative,Boundary}.cod "$d/booter/library/pcl/"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$parent/compiler.patch"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$scoped/compiler.patch"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$trial/../explicit-call-admission/compiler.patch"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$trial/../overload-selection/compiler.patch"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$trial/../overload-literals/compiler.patch"
patch -s -d "$d" --batch --fuzz=0 -p1 < "$trial/compiler.patch"
ln -s "$d/booter/library" "$w/build/lib/cod"
cd "$d"
"$sdk/bin/clang++" -std=c++20 -O0 -Iseed/shared -Iseed/shared/include -I"$sdk/include" seed/main.cc -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -lclang-cpp -lLLVM-23 -o "$z"
cd "$root"
out=$w/build
mkdir -p "$out"/{bin,lib}
ln -sf "$sdk/bin/clang" "$out/bin/"
ln -sf "$root/build/lib/"{libcod-llvm.a,libcod-runtime.a} "$out/lib/"
"$z" --translate "$c/__main__.cod" --emit-c-provider "$out" --emit-llvm "$out/driver.ll"
cmp build/first/cod_providers.h "$out/cod_providers.h"
cmp build/first/cod_providers.c "$out/cod_providers.c"
"$sdk/bin/clang" -O0 -c "$out/driver.ll" -o "$out/driver.o"
"$sdk/bin/clang" "$out/driver.o" \
    build/first/cod_providers.o \
    build/native/catalog_provider.o \
    build/native/command_diagnostics.o \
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
