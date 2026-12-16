#!/usr/bin/env bash
# Run after ./build.sh selfcheck. Keep the original layout workloads as controls.
set -euo pipefail
src=$(dirname "$0")
if (( $# == 0 )); then set -- build/bin/cod-booter build/checked/bin/cod-booter; fi
booters=("$@")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp/provider"
positive=0
negative=0

check() {
    local compiler file="$tmp/$1.cod"
    shift
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$file"
        "$compiler" --emit-c-provider "$file" "$tmp/provider"
        "$compiler" --run "$file" > "$tmp/actual"
        diff -u <(printf '%s\n' "$@") "$tmp/actual"
    done
    positive=$((positive + 1))
}

reject() {
    local compiler mode status file="$tmp/$1.cod"
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider --run; do
            args=("$mode" "$file")
            if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/provider"); fi
            rm -f "$tmp/provider"/cod_providers.{c,h}
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if [[ $status != 1 && $status != 2 && $status != 8 ]] ||
                ! grep -Fq "$2" "$tmp/log" || [[ -e $tmp/provider/cod_providers.c ]]; then
                echo "Unexpected $mode result for $1 ($status)" >&2
                cat "$tmp/log" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

# A constructor and a field initializer both leave a completed lexical target.
sed '/^proc read/i func id(key:const Key in O) -> UInt64 where [const owner O] { return key.id }
s/return base.id/return id(base)/' "$src/Shadow.cod" > "$tmp/Base.cod"
sed 's/id(base)/id(key)/' "$tmp/Base.cod" > "$tmp/Child.cod"
sed '/^data TaggedKey/,/^}/d; /const ref base/d; /if (base.id/d; /key.id <-/d
s/make TaggedKey(7, 2)/make Key(7)/; s/return id(key) .*/return id(key)/' "$tmp/Child.cod" > "$tmp/Flat.cod"
sed 's/make Key(7)/make Key { id <- 7:UInt64 }/' "$tmp/Flat.cod" > "$tmp/Fields.cod"
sed 's/key:const Key/key:const TaggedKey/' "$tmp/Child.cod" > "$tmp/Exact.cod"
check Flat 7
check Fields 7
check Exact 1111
check Base 711
check Child 711
sed '/^proc read/i func relay(key:const TaggedKey in O) -> UInt64 where [const owner O] { return id(key) }
s/return id(key) \*/return relay(key) */' "$tmp/Child.cod" > "$tmp/Relay.cod"
check Relay 711

# A borrow through Key updates the second field of the very same Label.
sed '/^proc test/i func read(key:const Label in O) -> UInt64 where [const owner O] { return key.id }\nproc bump(key:Key in O) -> void where [const owner O] { (key.id <- key.id + 1:UInt64):void }
s/    (base.id <- .*/    bump(label);\n    if (read(label) != base.id) return 3;/' "$src/Branch.cod" > "$tmp/Deep.cod"
check Deep 673 783 893
sed 's/bump(label)/bump(base)/' "$tmp/Deep.cod" > "$tmp/ThroughBase.cod"
check ThroughBase 673 783 893
sed 's/read(key:const Label/read(key:const Key/' "$tmp/Deep.cod" > "$tmp/DeepRead.cod"
check DeepRead 673 783 893
sed '/^proc test/,$d; s/^data /export data /; s/^func read/export func read/; s/^proc bump/export proc bump/' \
    "$tmp/DeepRead.cod" > "$tmp/Origin.cod"
sed '/^data Key/,/^proc bump/cusing "./Origin.cod" { Key as Base, TaggedKey, Label, read, bump }
s/ref base:Key/ref base:Base/' "$tmp/DeepRead.cod" > "$tmp/Distant.cod"
check Distant 673 783 893

# The caller cannot use the constructor's original selection to regain access.
sed 's/key:const Key/key:const TaggedKey/' "$tmp/Base.cod" > "$tmp/Down.cod"
sed 's/key:const Key/key:Key/' "$tmp/Base.cod" > "$tmp/WriteBase.cod"
sed 's/bump(label)/bump(view_key)/' "$tmp/Deep.cod" > "$tmp/WriteView.cod"
sed '/^data Key/i data Copy { id:UInt64 }
s/key:const Key/key:const Copy/' "$tmp/Child.cod" > "$tmp/Unrelated.cod"
sed 's/return id(key) .*/effect return id(key)/' "$tmp/Child.cod" > "$tmp/Depart.cod"
reject Down 'code 2)'
reject WriteBase 'code 7)'
reject WriteView 'code 7)'
reject Unrelated 'code 2)'
reject Depart 'cannot prove this call can enter after cleanup'

sed 's/key:const Key in O/key:const Key in O, other:const Key in O/
s/return id(key)/return id(key, key)/' "$tmp/Flat.cod" > "$tmp/Shared.cod"
check Shared 7
sed '/^proc read/i func relay(key:const Key in O) -> UInt64 where [const owner O] { const ref inner = make Key(3); return id(inner, key) }
s/return id(key, key)/return relay(key)/' "$tmp/Shared.cod" > "$tmp/OtherOwner.cod"
reject OtherOwner 'code 5)'

# Match by defining origin. Alias the parent and child and observe the update
# from both sides. A failed parent assertion or cleanup prevents entry.
sed 's/^data Key/export data Key/' "$src/Issued.cod" > "$tmp/Parent.cod"
cat >> "$tmp/Parent.cod" <<'COD'

export func id(key:const Key in O) -> UInt64 where [const owner O] { return key.id }
using symbol "std:io" @print
export proc bump(key:Key in O) -> void where [const owner O] {
    behave @print(key.id);
    (key.id <- key.id + 1:UInt64):void
}
COD
sed '1cusing "./Parent.cod" { TaggedKey as Ticket, Key as Root, id, bump }
s/        (previous <- key.id/        const ref base:Root = key;\n        bump(key);\n        if (key.id != 8:UInt64 || id(key) != base.id) return 3;\n        (previous <- id(base)/' "$src/Read.cod" > "$tmp/Client.cod"
check Client 7 89 41 41
sed 's/base:Root = key/base:Root = make Ticket(raw, 2)/;s/bump(key)/bump(base)/
s/key.id != 8:UInt64 || id(key) != base.id/key.id != 7:UInt64 || id(key) + 1:UInt64 != base.id/' "$tmp/Client.cod" > "$tmp/Separate.cod"
check Separate 7 89 41 41
sed 's/base:Root =/base:const Root =/;s/bump(key)/bump(base)/' "$tmp/Client.cod" > "$tmp/Readonly.cod"
reject Readonly 'code 7)'
cp "$tmp/Parent.cod" "$tmp/Another.cod"
sed '1cusing "./Parent.cod" { TaggedKey as Ticket, Key as Root, id }\nusing "./Another.cod" bump' "$tmp/Client.cod" > "$tmp/Foreign.cod"
reject Foreign 'code 2)'

# With the original private Key, call a local formal on the imported Ticket.
cp "$src/Issued.cod" "$tmp/"
sed '/^proc read/i func amount(key:const Ticket in O) -> UInt64 where [const owner O] { return key.id * 10:UInt64 + key.tag }
s/previous <- key.id .*key.tag/previous <- amount(key)/' "$src/Read.cod" > "$tmp/Ticket.cod"
check Ticket 79 41 41
printf '%d argument programs and %d rejections per booter across all three modes\n' "$positive" "$negative"
