#!/bin/bash
# Secondary private library root. Never edit the supplied prefix.
set -euo pipefail
ulimit -s 65536
here=$(realpath "$(dirname "$0")")/native
prefix=$(dirname "$(dirname "$(realpath "${1:?private booter}")")")
temp=$(mktemp -d)
trap 'rm -r -- "$temp"' EXIT
cp workloads/level-2/knowhow/seals/{Equality,Compare,Seals}.cod "$temp"
cp "$here"/{Pcl,Selection,Choose,Relay}.cod "$temp"
cd "$temp"
mkdir -p bin lib/cod/monad provider
cp "$prefix/bin/cod-booter" bin/
ln -s "$prefix/bin/clang" bin/
ln -s "$prefix"/lib/*.a lib/
for lib in "$prefix"/lib/cod/*; do
    if [[ ${lib##*/} != monad ]]; then ln -s "$lib" lib/cod/; fi
done
tool=$PWD/bin/cod-booter
original=$prefix/lib/cod/monad/__modu__.cod
trial=lib/cod/monad/__modu__.cod
replace() {
    { sed '/^export data (<|>)/,$d' "$original"
      tail -n+2 "$1"
      sed -n '/^export data (<$>)/,$p' "$original"; } > "$trial"
}
check() {
    "$tool" --check-declarations Choose.cod
    "$tool" --emit-c-provider Choose.cod provider
    diff -u <(echo "$1") <("$tool" --run Choose.cod)
    echo "$2 $1"
}
reject() {
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" Choose.cod)
        if [[ $mode == --emit-c-provider ]]; then args+=(provider); fi
        if "$tool" "${args[@]}" > log 2>&1; then echo "unexpected pass $1"; exit 1; fi
        grep -Fq "$1" log || { cat log; exit 1; }
    done
    echo "rejected $1"
}
replace "$here/Monad.cod"
check 3 reexport
sed -i 's/a <|> b/(<|>)(a, b)/' Relay.cod
check 3 prefix
cp "$here/Relay.cod" .
sed -i 's|./Pcl.cod|monad|' Relay.cod
check 3 original
cp "$here/Relay.cod" .
sed -i '/Compare.cod/d' Pcl.cod
check 1 caller-only-order
cp "$here/Pcl.cod" .
sed -i '/Compare.cod/d' Choose.cod
check 3 implementation-only-order
sed -i 's/left 600 (<|>)/right 600 (<|>)/' "$trial"
reject 'standard fixity'
replace "$here/Monad.cod"
sed -i "s/{ Alternative, (<|>) }/Alternative/" Relay.cod
reject 'selection'
cp "$here/Relay.cod" .
cp "$here/Pcl.cod" .
sed -i 's/, CrossEq\[A,B\], CrossComparable/, CrossComparable/' Selection.cod
reject 'ambiguous ordinary'
cp "$here/Selection.cod" .
# The real proposed action contract and its simpler callable-only reduction.
for actual in Alternative ActionOnly; do
    replace "$here/$actual.cod"
    reject 'action signatures and receiver call methods'
done
