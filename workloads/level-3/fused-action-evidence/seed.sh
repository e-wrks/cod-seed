#!/bin/bash
# Isolated translator and C-entry controls. Leave the translator for build.sh.
set -euo pipefail
ulimit -s 65536
here=$(realpath "$(dirname "$0")")
out=$(realpath -m "${1:?supply a fresh private directory}")
mkdir "$out"
mkdir "$out"/{bin,lib}
export TMPDIR=$out
git archive 54bf281 seed booter/shared booter/library | tar -xC "$out"
(cd "$out" && patch --batch --fuzz=0 -p1 < "$here/seed.patch")
ln -s ../booter/library "$out/lib/cod"
sdk=$PWD/.deps/llvm
tool=$out/bin/cod-seed
(cd "$out" && "$sdk/bin/clang++" -std=c++20 -O0 -Iseed/shared -Iseed/shared/include -I"$sdk/include" \
    seed/main.cc -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -lclang-cpp -lLLVM-23 -o "$tool")
expr=workloads/level-3/fixity-expressions
cp "$expr/PredicatePair.cod" "$out/"
sed -e '/using symbol/d' -e '/^behave/d' "$expr/CheckPredicateArguments.cod" > "$out/Predicate.cod"
cat >> "$out/Predicate.cod" <<'COD'
export proc "C" probe() -> UInt64 {
    return named_pair(false) + 2:UInt64 * named_pair(true)
         + 4:UInt64 * selected_pair(false) + 8:UInt64 * selected_pair(true)
}
COD
cat > "$out/run.c" <<'C'
#include "cod_providers.h"
#include <stdio.h>
int main(void) {
    uint64_t n;
    if (cod_native_probe_entry(&n)) return 1;
    printf("%llu\n", (unsigned long long)n);
}
C
observe() {
    for bits in 64 32; do
        "$tool" --translate "$1" --ptr-bits "$bits" --emit-llvm "$out/probe.ll" --emit-c-provider "$out"
        grep -F "@cod.lexical.entries = internal constant [$2 x ptr]" "$out/probe.ll"
        "$sdk/bin/clang" -I"$out" "${@:4}" "$out/probe.ll" "$out/cod_providers.c" "$out/run.c" build/lib/libcod-runtime.a -o "$out/test"
        test "$("$out/test")" = "$3"
        echo "$1 at $bits gave $3"
    done
}
observe "$out/Predicate.cod" 3 9
observe "$here/Handler.cod" 6 41
sed '/^scan();/,$d' workloads/level-2/native-here.cod > "$out/Offers.cod"
cat >> "$out/Offers.cod" <<'COD'
export proc "C" probe() -> UInt64 {
    scan();
    val n <- early_exit();
    observe_return(n);
    return n
}
COD
observe "$out/Offers.cod" 5 41 "$here/offers.c"
