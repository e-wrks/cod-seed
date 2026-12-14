#!/usr/bin/env bash
# Compile the reader and its two clients once. Only the graph changes.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../../..")
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
export TMPDIR="$scratch"
ulimit -s 65536
work=workloads/level-3/fixity-expressions
cd "$scratch"
ln -s "$repo/booter" booter
mkdir -p "$work"
cp "$here"/../*.cod "$here"/../*.cost "$work/"
cp "$here"/*.cod "$work/"
cp -r "$here/../reusable-rule" "$work/"
clang="$repo/.deps/llvm/bin/clang"
booter="$repo/build/checked/bin/cod-booter"
for name in CheckReader IndexedCosts; do
    "$booter" --check-declarations "$work/$name.cod"
    "$booter" "$work/$name.cod" "$name.o"
    "$clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -I"$repo/build/first" \
        "$name.o" "$repo/build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c \
        "$repo/build/lib/libcod-runtime.a" -o "$name"
done
cd "$work"
check() {
    local expected=$1 observed
    shift
    printf '%s\n' "$@" >cost.graph
    observed=$("$scratch/CheckReader" | paste -sd/)
    if [[ $observed != "$expected" ]]; then
        echo "Expected $expected, got $observed" >&2
        cat cost.graph >&2
        exit 1
    fi
}
for entry in E S; do
    check 10/131 N--- M0-- C015 Q--- G5-- "${entry}342"
    "$scratch/IndexedCosts" >result
    diff -u <(printf '1\n%.0s' {1..25}) result
    check 10/121 N--- M0-- C015 Q--- G5-- "${entry}341"
    check 10/132 N--- R--- M1-- C126 Q--- G6-- "${entry}453"
    # Missing conversion, unguarded bypass, invalid reentry, unknown
    # operation and two distinct Name identities on one optional call.
    check 0 N--- M0-- C015 Q--- G5-- "${entry}340"
    check 0 N--- M0-- C015 Q--- G5-- "${entry}345"
    check 0 N--- M0-- C011 Q--- G5-- "${entry}342"
    check 0 N--- M0-- C015 Q--- G1-- "${entry}342"
    check 0 N--- M0-- C015 X--- G5-- "${entry}342"
    check 0 N--- R--- M1-- C026 Q--- G6-- "${entry}453"
    check 0 N--- M0-- C015 Q--- G5-- "${entry}942"
    echo "$entry passed the grammar changes, rejections and 25 cost checks"
done
