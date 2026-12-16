#!/bin/bash
# Run from the seed root with its 1259b0c installation and an unused output path.
set -eu
ulimit -s 65536
here=$(realpath "$(dirname "$0")")
s=$(realpath -m "${1:?supply a new directory outside the checkout}")
mkdir "$s"
mkdir "$s"/{bin,lib,exp}
export TMPDIR=$s
git archive e7ba881 booter | tar -xC "$s/exp"
for change in action-receivers/trial capability-selection action-capabilities action-contracts \
              native-action-bind generic-action-architecture fused-action-evidence; do
    (cd "$s/exp" && patch --batch --fuzz=0 -p1 < "$here/../$change/compiler.patch")
done
# Independent cost/control variant for non-graph activation records.
if [[ ${TAG_ACTIVATIONS:-0} == 1 ]]; then
    (cd "$s/exp" && patch --batch --fuzz=0 -p1 < "$here/activation.patch")
fi
ln -s "$s/exp/booter/library" "$s/lib/cod"
ln -s "$PWD"/build/lib/libcod-runtime.a "$s/lib/"
ln -s "$PWD/.deps/llvm/bin/clang" "$s/bin/clang"
clang=$PWD/.deps/llvm/bin/clang
u=$s/exp/booter
c=$u/shared/native/llvm/cod_llvm_commands.c
"$clang" -I"$u/shared" -I"$u/shared/include" -I.deps/llvm/include -std=c11 -O1 -Wall -Wextra -Werror -pedantic-errors -c "$c" -o "$s/cod_llvm_commands.o"
.deps/llvm/bin/llvm-ar rcs "$s/lib/libcod-llvm.a" "$s/cod_llvm_commands.o" build/native/cod_llvm_object.o
"${2:-build/bin/cod-seed}" --translate "$s/exp/booter/cod/__main__.cod" --emit-c-provider "$s" --emit-llvm "$s/driver.ll"
cmp "$s/cod_providers.h" \
    build/first/cod_providers.h
cmp "$s/cod_providers.c" \
    build/first/cod_providers.c
"$clang" -O0 -c "$s/driver.ll" -o "$s/driver.o"
"$clang" "$s/driver.o" \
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
    "$s/lib/libcod-llvm.a" -L"$PWD/.deps/llvm/lib" -Wl,-rpath,"$PWD/.deps/llvm/lib" -lLLVM-23 -o "$s/bin/cod-booter"
