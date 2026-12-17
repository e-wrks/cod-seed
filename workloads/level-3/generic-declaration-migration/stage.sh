#!/usr/bin/env bash
# Use a private archive so the primary executables keep their matching library.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "${1:?new stage directory}")
cd "$here/../../.."
base=4cda96e0a89bdddc385badd6aa0a0f591efba3e4
mkdir "$out"
git archive "$base" Makefile build.sh seed booter workloads | tar -xC "$out"
cmp "$out/booter/toolchain/linux-64.explicit" .deps/installed.explicit
test -x .deps/llvm/bin/clang
test -x .deps/llvm/bin/llvm-config
ln -s "$PWD/.deps" "$out/.deps"
cd "$out"
patch -s --fuzz=0 --batch -p1 < "$here/readers.patch"
python3 "$here/bootstrap.py"
python3 "$here/inputs.py"
