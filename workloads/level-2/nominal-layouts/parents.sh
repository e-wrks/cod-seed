#!/bin/bash
set -euo pipefail
booter=$1
src=$(dirname "$0")
original=$src/../ordinary-construction
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
check() {
    local input=$1
    shift
    "$booter" --check-declarations "$input"
    "$booter" --run "$input" > "$tmp/actual"
    diff -u <(printf '%s\n' "$@") "$tmp/actual"
}
reject() {
    for mode in --check-declarations --run; do
        if "$booter" "$mode" "$1" > "$tmp/log" 2>&1; then
            echo "unexpected success in $mode for $1" >&2
            exit 1
        fi
        grep -F "${2:-error:}" "$tmp/log" > /dev/null || { cat "$tmp/log" >&2; exit 1; }
    done
}
check "$original/CheckFlat.cod" 9 41 41 79 4
check "$original/CheckChoice.cod" 79
check "$original/CheckParent.cod" 79 41 41
check "$original/CheckArgument.cod" 9 41 41
check "$original/CheckShadow.cod" 9
check "$original/CheckSlots.cod" 119 81
for input in "$original"/{FlatEarly,FlatOmitted,RejectBefore,RejectInstead,RejectQualified,RejectTwice}.cod; do
    reject "$input"
done
check "$src/Branch.cod" 673 783 893
check "$src/Shadow.cod" 711
check "$src/Read.cod" 79 41 41
sed '/const ref key =/d;s/const Key = key/const Key = make TaggedKey(7, 2)/;/if (base.id/d;/key.id <-/d;s/return base.id .*/return base.id/' "$src/Shadow.cod" > "$tmp/Direct.cod"
check "$tmp/Direct.cod" 7
cp "$src/Issued.cod" "$tmp/"
sed 's/    super(raw);/    if (raw == 7:UInt64) { super(raw) } else { super(raw) };/' "$original/CheckParent.cod" > "$tmp/Choose.cod"
check "$tmp/Choose.cod" 79 41 41
sed -e 's/    super(raw);/    if (raw == 0:UInt64) { throw IndexOutOfBoundsError(raw, 0:UInt64) } else { super(raw) };/' \
    -e 's/AssertionFailedError/IndexOutOfBoundsError/g' "$original/CheckParent.cod" > "$tmp/Depart.cod"
check "$tmp/Depart.cod" 79 41 41
sed 's/    super(raw);/    if (raw == 7:UInt64) { super(raw) };/;s/mark + id/mark/' "$tmp/Issued.cod" > "$tmp/Skip.cod"
reject "$tmp/Skip.cod" 'without initializing the storage parent'
sed 's/    super(raw);/    if (raw == 7:UInt64) { super(raw) }; super(raw);/' "$tmp/Issued.cod" > "$tmp/Mixed.cod"
reject "$tmp/Mixed.cod" 'cannot be initialized twice'
sed 's/    super(raw);/    if (raw == 7:UInt64) { super(raw) } else { super(id) };/' "$tmp/Issued.cod" > "$tmp/Early.cod"
reject "$tmp/Early.cod" 'before super'
sed '/const ref base/a\    (base.id <- 10:UInt64):void;' "$src/Shadow.cod" > "$tmp/Readonly.cod"
reject "$tmp/Readonly.cod"
sed '/^data Key/i region Other {}
/const ref key/i\    own region other:Other <- make region() {};
s/base:const Key =/base:const Key in other =/' "$src/Shadow.cod" > "$tmp/Other.cod"
reject "$tmp/Other.cod" 'Other.cod:16:5'
sed '/^data Key/i data CopyKey { id:UInt64 }
s/base:const Key =/base:const CopyKey =/' "$src/Shadow.cod" > "$tmp/Coincide.cod"
reject "$tmp/Coincide.cod" 'Coincide.cod:15:5'
sed '/const ref key =/a\        (key.id <- 11:UInt64):void;' "$src/Read.cod" > "$tmp/Edit.cod"
check "$tmp/Edit.cod" 119 41 41
sed 's/const ref key =/const ref key:const Ticket =/' "$tmp/Edit.cod" > "$tmp/ReadonlyTicket.cod"
reject "$tmp/ReadonlyTicket.cod"
for change in 'Ticket(raw, 2)' 'make Key(raw)' 'make Ticket(raw)' 'make Ticket(raw, false)' 'make Ticket { tag <- raw }'; do
    sed "s/make Ticket(raw, 2)/$change/" "$src/Read.cod" > "$tmp/Invalid.cod"
    reject "$tmp/Invalid.cod"
done
