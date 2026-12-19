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
    local compiler file="$tmp/$1.cod" events="$tmp/$1.events"
    shift
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$file"
        "$compiler" --emit-c-provider "$file" "$tmp/provider"
        rm -f "$tmp/client.o"
        "$compiler" "$file" "$tmp/client.o"
        test -s "$tmp/client.o"
        "$compiler" --run "$file" > "$tmp/actual"
        diff -u <(printf '%s\n' "$@") "$tmp/actual"
        if [[ -e $events ]]; then
            .deps/llvm/bin/clang -DTRACE_MOVES -Wl,--wrap=mremap "$tmp/client.o" \
                workloads/level-3/fixity-expressions/observe_move.c build/lib/libcod-runtime.a -o "$tmp/linked"
            "$tmp/linked" > "$tmp/actual" 2> "$tmp/trace"
            diff -u <(printf '%s\n' "$@") "$tmp/actual"
            diff -u "$events" "$tmp/trace"
        fi
    done
    positive=$((positive + 1))
}

reject() {
    local compiler mode status file="$tmp/$1.cod"
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider object --run; do
            args=("$mode" "$file")
            if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/provider"); fi
            if [[ $mode == object ]]; then args=("$file" "$tmp/rejected.o"); fi
            rm -f "$tmp/provider"/cod_providers.{c,h} "$tmp/rejected.o"
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if [[ $status != 1 && $status != 2 && $status != 8 ]] ||
                ! grep -Fq "$2" "$tmp/log" ||
                [[ -e $tmp/provider/cod_providers.c || -e $tmp/provider/cod_providers.h || -e $tmp/rejected.o ]]; then
                echo "Unexpected $mode result for $1 ($status)" >&2
                cat "$tmp/log" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

# A constructor and a field initializer both leave a completed lexical target.
sed '/^proc read/i func id(key:const Key in O) -> UInt64 forall[const owner O] { return key.id }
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
sed '/^proc read/i func relay(key:const TaggedKey in O) -> UInt64 forall[const owner O] { return id(key) }
s/return id(key) \*/return relay(key) */' "$tmp/Child.cod" > "$tmp/Relay.cod"
check Relay 711

# A borrow through Key updates the second field of the very same Label.
sed '/^proc test/i func read(key:const Label in O) -> UInt64 forall[const owner O] { return key.id }\nproc bump(key:Key in O) -> void forall[const owner O] { (key.id <- key.id + 1:UInt64):void }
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
sed '/^proc read/i func relay(key:const Key in O) -> UInt64 forall[const owner O] { const ref inner = make Key(3); return id(inner, key) }
s/return id(key, key)/return relay(key)/' "$tmp/Shared.cod" > "$tmp/OtherOwner.cod"
reject OtherOwner 'code 5)'

# Match by defining origin. Alias the parent and child and observe the update
# from both sides. A failed parent assertion or cleanup prevents entry.
sed 's/^data Key/export data Key/' "$src/Issued.cod" > "$tmp/Parent.cod"
cat >> "$tmp/Parent.cod" <<'COD'

export func id(key:const Key in O) -> UInt64 forall[const owner O] { return key.id }
using symbol "std:io" @print
export proc bump(key:Key in O) -> void forall[const owner O] {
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
sed '/^proc read/i func amount(key:const Ticket in O) -> UInt64 forall[const owner O] { return key.id * 10:UInt64 + key.tag }
s/previous <- key.id .*key.tag/previous <- amount(key)/' "$src/Read.cod" > "$tmp/Ticket.cod"
check Ticket 79 41 41

# Keep the same consumer for the bound and immediate operands. The placement
# precedes the fields of an initializer and follows the constructor arguments.
for name in Flat Fields Ticket; do
    case $name in
        Flat) expr='make Key(7)'; placed="$expr in work"; expected=(7) ;;
        Fields) expr='make Key { id <- 7:UInt64 }'; placed='make Key in work { id <- 7:UInt64 }'; expected=(7) ;;
        Ticket) expr='make Ticket(raw, 2)'; placed="$expr in work"; expected=(79 41 41) ;;
    esac
    sed "/const ref key =/d; s/(key)/($expr)/" "$tmp/$name.cod" > "$tmp/${name}Immediate.cod"
    sed '/^proc read/i region Desk {}
         /^proc read/a\    own region work:Desk <- make region() {};
        ' "$tmp/$name.cod" | sed "s/$expr/$placed/" > "$tmp/${name}Work.cod"
    sed "/const ref key =/d; s/(key)/($placed)/" "$tmp/${name}Work.cod" > "$tmp/${name}Now.cod"
    check "${name}Immediate" "${expected[@]}"
    check "${name}Work" "${expected[@]}"
    check "${name}Now" "${expected[@]}"
done

# Even with no name for the parent in the client, only the successful
# construction reaches the provider's Key reader.
cat >> "$tmp/Parent.cod" <<'COD'
export proc number(key:const Key in O) -> UInt64 forall[const owner O] {
    behave @print(key.id);
    return key.id
}
COD
sed '1cusing "./Parent.cod" { TaggedKey as Ticket, number }
     /^func amount/d; s/amount(make/number(make/' "$tmp/TicketNow.cod" > "$tmp/Ancestor.cod"
check Ancestor 7 7 41 41
sed 's/ref key =/ref key:Ticket in work =/' "$tmp/TicketWork.cod" > "$tmp/Explicit.cod"
check Explicit 79 41 41
sed '/own region work/a\    own region other:Desk <- make region() {};
     s/:Ticket in work =/:Ticket in other =/' "$tmp/Explicit.cod" > "$tmp/WrongOwner.cod"
reject WrongOwner 'code 6)'
sed 's/key:Ticket in work =/key:const Ticket in work =/;s/amount(key:const/amount(key:/' \
    "$tmp/Explicit.cod" > "$tmp/ReadonlyWork.cod"
reject ReadonlyWork 'code 7)'
sed 's/key:const Key in O/key:const Key in O, other:const Key in O/
     /own region work/a\    own region extra:Desk <- make region() {};
     s/in work)$/in work, make Key(9) in extra)/' "$tmp/FlatNow.cod" > "$tmp/Pair.cod"
reject Pair 'code 6)'
sed 's/in extra)/in work)/' "$tmp/Pair.cod" > "$tmp/Same.cod"
check Same 7
sed '/^proc read/i func pass(base:Key in O) -> UInt64 forall[const owner O] { return id(make Key(7) in O) }
     s/return id(key)/return pass(key)/' "$tmp/FlatWork.cod" > "$tmp/Denied.cod"
reject Denied 'const owner cannot supply allocation access'
sed '/^proc read/i func escape(base:const Key in O) -> ref const Key in O forall[const owner O] { own region inner:Desk <- make region() {}; return make Key(7) in inner }
     s/return id(key)/return id(escape(key))/' "$tmp/FlatWork.cod" > "$tmp/Escape.cod"
reject Escape 'code 10)'
sed 's/id:UInt64/id:UInt8/;s/raw:UInt64/raw:UInt8/;s/return key.id/return key.id:UInt64/' \
    "$tmp/FlatWork.cod" > "$tmp/Narrow.cod"
reject Narrow 'ordinary construction is outside the supported compiler profile'
sed 's/make Key(7) in work/make Key(7) in here/' "$tmp/Narrow.cod" > "$tmp/NarrowLex.cod"
check NarrowLex 7

# This private parent still occupies two words with id at offset eight.
# Its first field occupies one byte, so a word store is unproved even though
# the total extent and every field's starting offset match.
sed 's/Key { id:UInt64/Key { prefix:UInt8, id:UInt64/
     /^func Key(raw/a\    prefix <- 1:UInt8;
    ' "$src/Issued.cod" > "$tmp/Padded.cod"
sed '1s/Issued/Padded/' "$tmp/TicketImmediate.cod" > "$tmp/PaddedLex.cod"
sed '1s/Issued/Padded/' "$tmp/TicketNow.cod" > "$tmp/PaddedWork.cod"
check PaddedLex 79 41 41
reject PaddedWork 'ordinary construction is outside the supported compiler profile'
sed 's/make Key(7) in work/make Key(7) in static/' "$tmp/FlatWork.cod" > "$tmp/Static.cod"
reject Static "the 'static' literal owner cannot allocate"

cp "$src"/{Prepare,Move}.cod "$tmp/"
check Prepare 1 41 0 2 41 8 3 2 41 7 3 9 37

# Growth through the completed field sees the real capacity. Performing
# the same allocation during entry would invalidate its field addresses.
sed -n '/^array Growth/,/^}/p' "$src/Move.cod" > "$tmp/growth"
cat "$tmp/growth" > "$tmp/Capacity.cod"
cat >> "$tmp/Capacity.cod" <<'COD'
using symbol "std:io" @print
using "std:exceptions" RegionCapacityExceededError
region Desk {}
data Key { id:UInt64 }
func Key(raw:UInt64) { id <- raw }
proc trial() -> UInt64 {
    own region work:Desk <- make region(32:UInt64 -> max_backing_size) {};
    try {
        const ref key = make Key(7) in work;
        return grow(key.id)
    } catch (error:const RegionCapacityExceededError) { return 41 }
}
behave @print(trial());
COD
check Capacity 41
sed 's/id <- raw }/id <- raw; val copy <- grow(id); assert copy == raw }/;s/return grow(key.id)/return key.id/' \
    "$tmp/Capacity.cod" > "$tmp/During.cod"
reject During 'code 5)'
sed '/^array Growth/,/^}/cfunc grow(ref arg:const UInt64 in A) -> UInt64 forall[const owner A] { return arg }' \
    "$tmp/During.cod" > "$tmp/Observe.cod"
check Observe 7
cat "$tmp/growth" > "$tmp/Allocating.cod"
sed 's/^    id <- raw$/    id <- raw;\n    defer { grow(id):void }/' "$src/Issued.cod" >> "$tmp/Allocating.cod"
sed '1s/Issued/Allocating/' "$tmp/TicketImmediate.cod" > "$tmp/CleanupLex.cod"
sed '1s/Issued/Allocating/' "$tmp/TicketNow.cod" > "$tmp/CleanupWork.cod"
check CleanupLex 79 41 41
reject CleanupWork 'ordinary construction is outside the supported compiler profile'

# Force relocation while preparing the constructor and again before read.
sed 's/return read(make Key(grow(anchor.id)) in work, grow(anchor.id))/const ref key = make Key(grow(anchor.id)) in work;\n    val extra <- grow(anchor.id);\n    return read(key, extra)/' \
    "$tmp/Move.cod" > "$tmp/Bound.cod"
sed 's/make Key(grow(anchor.id)) in work/make Key in work { id <- grow(anchor.id) }/' \
    "$tmp/Move.cod" > "$tmp/MoveInit.cod"
for name in Move Bound MoveInit; do
    printf '%s\n' 'large move' move 'large move' move > "$tmp/$name.events"
    check "$name" 77 77
done
sed '/^proc test/i region Desk {}\narray Growth[UInt64]:UInt8
     /^proc test/a\    own region work:Desk <- make region() {};
     s/make Label(raw)/make Label(raw) in work/
     /    bump(base)/i\    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in work;
    ' "$tmp/ThroughBase.cod" > "$tmp/DeepMove.cod"
printf 'large move\n%.0s' 1 2 3 > "$tmp/DeepMove.events"
check DeepMove 673 783 893
sed '/^region Desk/i array Growth[UInt64]:UInt8
     /const ref key =/a\        const ref growth = make Growth(1048576:UInt64, 7:UInt8) in work;
    ' "$tmp/TicketWork.cod" > "$tmp/MoveTicket.cod"
printf 'large move\n' > "$tmp/MoveTicket.events"
check MoveTicket 79 41 41
printf '%d argument programs and %d rejections per booter across four modes, five linked move traces\n' "$positive" "$negative"
