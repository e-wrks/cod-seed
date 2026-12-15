#!/bin/sh
set -eu
booter=$1
source_dir=$(dirname "$0")/../../level-1/modules
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp "$source_dir/Amounts.cod" "$tmp/"
sed '/    case discount/,$ {
    s/case discount/case sale/
    s/Saved { val value <- amount/Recorded { val value <- charged/
    s/None ->/Pending ->/
}' "$source_dir/CheckAmounts.cod" > "$tmp/Sale.cod"
check_sale() {
    "$booter" --check-declarations "$tmp/$1.cod"
    actual=$("$booter" --run "$tmp/$1.cod")
    test "$actual" = "$2
$2" || { echo "$1 gave $actual" >&2; exit 1; }
}
check_sale Sale 4200
sed 's/Recorded in shop { charged <- 4200 }/Pending in shop {}/' "$tmp/Sale.cod" > "$tmp/Pending.cod"
check_sale Pending 7
sed 's/value <- charged/value <- amount/' "$tmp/Sale.cod" > "$tmp/WrongAmount.cod"
for mode in --check-declarations --run; do
    if "$booter" "$mode" "$tmp/WrongAmount.cod" > "$tmp/log" 2>&1; then exit 1; fi
    grep -q 'checked field of the selected type' "$tmp/log"
done

# The intervening allocation moves shop before inspecting the sum.
root=$(cd "$(dirname "$0")/../../.." && pwd)
sed 's/Rows(2, 4200)/Rows(131072, 4200)/' "$tmp/Sale.cod" > "$tmp/Moved.cod"
"$booter" --check-declarations "$tmp/Moved.cod"
"$booter" "$tmp/Moved.cod" "$tmp/moved.o"
"$root/.deps/llvm/bin/clang" "$tmp/moved.o" "$root/workloads/level-3/fixity-expressions/observe_move.c" \
    -Wl,--wrap=mremap "$root/build/lib/libcod-runtime.a" -o "$tmp/moved"
"$tmp/moved" > "$tmp/output"
printf 'result region moved\n4200\nresult region moved\n4200\n' | diff -u - "$tmp/output"

sed -i 's/Recorded { charged/Recorded { register:UInt64, charged/' "$tmp/Amounts.cod"
sed 's/Sale {/Sale as Ticket {/;s/ref sale =/ref sale:const Ticket in shop =/;s/{ charged <-/{ register <- 17; charged <-/;s/charged } ->/charged, } ->/' "$tmp/Sale.cod" > "$tmp/Ticket.cod"
check_sale Ticket 4200
