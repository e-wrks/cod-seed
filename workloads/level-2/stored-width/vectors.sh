#!/bin/bash
# Each native observer runs once per regional link width.
set -euo pipefail
compiler=${1:-build/checked/bin/cod-booter}
src=workloads/level-2/vector-append.cod
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
verify() {
    local input="$tmp/$1.cod"
    "$compiler" --check-declarations "$input"
    "$compiler" --emit-c-provider "$input" "$tmp"
    "$compiler" "$input" "$tmp/vector.o"
    .deps/llvm/bin/clang -O1 -I"$tmp" -Ibooter/shared -Ibooter/shared/include -Ibooter/shared/runtime \
        -Wl,--wrap=cod_lang_region_reserve "$tmp"/{vector.o,cod_providers.c} \
        workloads/level-2/vector-append-observer.c build/lib/libcod-runtime.a -o "$tmp/check"
    echo "$1"
    "$tmp/check"
}
reject() {
    sed "$2" "$tmp/$1.cod" > "$tmp/Reject.cod"
    if "$compiler" --check-declarations "$tmp/Reject.cod" 2>"$tmp/error"; then exit 1; fi
    grep -F "Reject.cod:$3:" "$tmp/error"
}
cp "$src" "$tmp/Original.cod"
verify Original
sed 's/ref old =/ref old:const UInt8 in work =/' "$src" > "$tmp/Byte.cod"
verify Byte
sed '/^export proc "C" append_visits/,$ { s/UInt8/UInt64/g; s/return visits\[1:UInt32\]:UInt64/return visits[1:UInt32]/; }' \
    "$tmp/Byte.cod" > "$tmp/Word.cod"
verify Word
reject Byte 's/old:const UInt8 in work/old:UInt8 in work/' 54
reject Byte 's/old:const UInt8 in work/old:UInt8/' 54
reject Byte '/const ref old:/i\    own region other:Visits <- make region(width -> ptr_bits) { id <- width };
    s/old:const UInt8 in work/old:const UInt8 in other/' 55
patch -s -o "$tmp/Pointers.cod" "$src" < "$(dirname "$0")/pointers.diff"
verify Pointers
reject Pointers '/slip.append(null in order);/i\    own region other:Visits <- make region(width -> ptr_bits) { id <- width };
    s/append(null in order)/append(null in other)/' 26
reject Pointers 's/ref present:const Sheet in order/ref present:Sheet in order/' 35
reject Pointers '0,/slip.append(order.f);/s//const ref view:const Sheet in order = order.f;\n    slip.append(view);/' 25
sed 's/slip.append(null in order);/ptr empty:Sheet in order = null in order;\n    slip.append(empty);/' "$tmp/Pointers.cod" > "$tmp/Bound.cod"
verify Bound
sed -e '0,/case slip\[0:UInt64\] of/s//ptr held:const Sheet in order = slip[0:UInt64];\n    case held of/' \
    -e 's/    return case slip\[3:UInt64\] of/    (held = slip[3:UInt64]):void;\n    return case held of/' \
    "$tmp/Pointers.cod" > "$tmp/Held.cod"
verify Held
