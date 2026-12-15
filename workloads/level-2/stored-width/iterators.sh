#!/bin/bash
set -euo pipefail
compiler=${1:-build/checked/bin/cod-booter}
src=workloads/level-2/packing-slip
dir=$(dirname "$0")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
check() {
    "$compiler" --check-declarations "$tmp/$1.cod"
    "$compiler" --run "$tmp/$1.cod" > "$tmp/output"
    diff -u <(printf '%s\n' "$2") "$tmp/output"
}
reject() {
    if "$compiler" --check-declarations "$tmp/$1.cod" 2> "$tmp/error"; then exit 1; fi
    grep -F "$1.cod:$2:" "$tmp/error"
}
cp "$src"/*.cod "$tmp/"
check CheckZip $'41\n41'
check CheckPacking $'41\n41'
patch -s -d "$tmp" -p0 < "$dir/quantity.diff"
sed -i 's/]:UInt64/]:UInt32/;s/Iterable\[UInt64\]/Iterable[UInt32]/;s/current() -> UInt64/current() -> UInt32/' "$tmp/Quantities.cod"
check CheckZip $'41\n41'
sed '/^default/a using symbol "std:io" @print;
    /advance()/ { s/export func/export proc/
    a\    behave @print(self.index);
    }' "$src/Quantities.cod" > "$tmp/Quantities.cod"
reject CheckPacking 13
sed -i 's/export func rows/export proc rows/' "$tmp/Rows.cod"
sequence=$'0\n1\n2\n3\n0\n1\n2\n3\n0\n1\n41'
check CheckPacking "$sequence"$'\n'"$sequence"
sed '/total <-:+/c\        return quantity;
    /^proc check/,$d' "$tmp/CheckPacking.cod" > "$tmp/First.cod"
echo 'behave @print(tally(32:UInt64, "AFBF", false));' >> "$tmp/First.cod"
check First 11
cp "$dir"/{Offer,Line}.cod "$tmp/"
check Offer 73
sed '0,/return anchor/s//return count/' "$dir/Offer.cod" > "$tmp/Leave.cod"
reject Leave 10
sed 's/assert count == 17:UInt64/(count <- 2:UInt64):void/' "$dir/Offer.cod" > "$tmp/Write.cod"
reject Write 9
