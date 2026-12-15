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
sed -i 's/Recorded { charged/Recorded { register:UInt64, charged/' "$tmp/Amounts.cod"
sed 's/Sale {/Sale as Ticket {/;s/ref sale =/ref sale:const Ticket in shop =/;s/{ charged <-/{ register <- 17; charged <-/;s/charged } ->/charged, } ->/' "$tmp/Sale.cod" > "$tmp/Ticket.cod"
check_sale Ticket 4200
