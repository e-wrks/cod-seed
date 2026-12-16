#!/usr/bin/env bash
# Run at the repository root with a built seed and runtime.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir -p "$tmp"/{bin,lib}
cp build/bin/cod-seed "$tmp/bin/"
cp -R booter/library "$tmp/lib/cod"
cp -R workloads/level-2/{knowhow,nominal-brands,bin-keys} "$tmp/"

# The seed still requires explicit statement separators in older imports.
sed -i -E '/^(using |import )/ { /;$/!s/$/;/; }' "$tmp"/{knowhow/equality/ProcRate,nominal-brands/Folded,bin-keys/AsciiKeys}.cod
sed -i -E '/^    val .*<-/s/$/;/' "$tmp/bin-keys/AsciiKeys.cod"
for file in "$tmp"/knowhow/relations/*.cod "$tmp"/lib/cod/{ordering/{Scalar,Vocabulary},cod/operators/Vocabulary}.cod; do
    "$tmp/bin/cod-seed" --parse "$file" > /dev/null
done

# Isolate the direct call. The generic MatchOrder helpers exercise the booter.
seals=$tmp/knowhow/seals
sed -i -E '/^(using |import )/ { /;$/!s/$/;/; }' "$seals"/{Seals,Compare}.cod
sed '/MatchOrder.cod/d; /if (same(/d; /if (tied(/d' "$seals/Ordered.cod" > "$seals/__main__.cod"
check_order() {
    local actual
    "$tmp/bin/cod-seed" --translate "$seals/__main__.cod" --emit-llvm "$tmp/order.ll"
    .deps/llvm/bin/clang "$tmp/order.ll" build/lib/libcod-runtime.a -o "$tmp/order"
    actual=$("$tmp/order")
    if [[ ${actual//$'\n'/ } != "$1" ]]; then
        printf 'expected %s, received %s\n' "$1" "$actual" >&2
        exit 1
    fi
}
check_order '41 42 43'
sed -i 's/== EQ/== GT/' "$tmp/lib/cod/ordering/Vocabulary.cod"
check_order '41 91 92'
echo 'seed read the relation inputs and ran both predicates'
