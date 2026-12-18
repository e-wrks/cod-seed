#!/bin/bash
# Real clients against the built driver. The parser and the fixed-cap
# controls each use their own previously checked library vocabulary.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
out=$(realpath "${1:?built private directory}")
cd "$here/../../.."
level=workloads/level-3
pin=2396a80dda7eab443b716bc3ab450183f30cfa42
for input in bind-passability/{Concrete,Twice} two-formals/Decide bind-widening/WidthBind bind-loan/PickBind; do
    git show "$pin:$level/$input.cod" | cmp - "$level/$input.cod"
done
sha256sum --quiet -c "$out/preserve"
tmp=$(mktemp -d "$out/check.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
export TMPDIR=$tmp
for variant in ordinary guarded; do
    dest=$tmp/$variant
    mkdir -p "$dest"/{bin,lib}
    ln "$out/build/bin/cod-booter" "$dest/bin/"
    ln -s "$out/build/bin/clang" "$dest/bin/"
    ln -s "$out/build/lib/"*.a "$dest/lib/"
    cp -a "$out/booter/library" "$dest/lib/cod"
    if [[ $variant == ordinary ]]; then
        cp "$here"/ordinary/*.cod "$dest/lib/cod/monad/"
    else
        cp -r "$here/guarded/." "$dest/lib/cod/"
    fi
done

check() {
    local tool=$1 file=$level/$2.cod provider=$tmp/provider-${2##*/}
    mkdir "$provider"
    if [[ $2 == member-origin/Aliases ]]; then
        cp "$file" "$level"/cap-inclusion/{Rate,Other}.cod "$tmp/"
        file=$tmp/Aliases.cod
    fi
    "$tool" --check-declarations "$file"
    "$tool" --emit-c-provider "$file" "$provider"
    test -s "$provider/cod_providers.c" && test -s "$provider/cod_providers.h" || return 1
    "$tool" --run "$file" > "$tmp/actual"
    diff -u <(printf '%s\n' "$3") <(paste -sd ' ' "$tmp/actual")
    printf '%s passed\n' "$2"
}
driver=$out/build/bin/cod-booter
check build/checked/bin/cod-booter member-origin/Aliases '19 42 19 48 90 19 42'
check "$driver" member-origin/Quote '19 42 19 48 90 19 42'
check "$driver" boolean-retry/EmptyThenFalse '9 20 1 0 40 0 2 0'
check "$tmp/guarded/bin/cod-booter" shared-bind/Fresh '9 40 51 0 0 1 0 99'
check "$tmp/guarded/bin/cod-booter" shared-bind/Reader \
    '9 10 20 60 0 1 1 99 10 30 40 51 0 0 1 0 99 10 41 52 0 0 2 0 99 10 20 41 52 7 0 2 1 99 10 41 1 1 88 1 114 99'
check "$tmp/ordinary/bin/cod-booter" bind-widening/WidthBind '42 141 400'
check "$tmp/ordinary/bin/cod-booter" bind-loan/PickBind '50 49 49 50 50 49'
check "$tmp/ordinary/bin/cod-booter" bind-cap/OrdinaryFee '42 3 141 400 3'

# An unrelated declaration cannot authorize the read. Retain the second
# diagnostic and never publish a provider from this rejected module.
sed 's/using Rate::/using Audit::/' "$level/member-origin/Quote.cod" > "$tmp/Wrong.cod"
echo 'func later() -> UInt64 { return (2:Int64) }' >> "$tmp/Wrong.cod"
mkdir "$tmp/rejected"
status=0
"$driver" --emit-c-provider "$tmp/Wrong.cod" "$tmp/rejected" > "$tmp/output" 2> "$tmp/log" || status=$?
test "$status" = 1
test ! -s "$tmp/output"
grep -F '14:5: error: the receiver requires a symbol outside the declared cap' "$tmp/log"
grep -F 'Wrong.cod::Rate::@adjust' "$tmp/log"
grep -F '26:33: error: operand checking failed (code 10)' "$tmp/log"
test -z "$(ls -A "$tmp/rejected")"
sha256sum --quiet -c "$out/preserve"
