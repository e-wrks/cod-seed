#!/bin/bash
set -euo pipefail
booter=$1
src=$(dirname "$0")
old=$src/../tail-transfer
root=$src/../../..
clang=$root/.deps/llvm/bin/clang
runtime=$(dirname "$(realpath "$booter")")/../lib/libcod-runtime.a
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT

check() {
    local input=$1
    shift
    "$booter" --check-declarations "$input"
    "$booter" --run "$input" > "$tmp/got"
    diff -u <(printf '%s\n' "$@") "$tmp/got"
}
mkdir "$tmp/rejected"
reject() {
    local mode
    local -a output
    for mode in --check-declarations --emit-c-provider --run; do
        output=()
        if [[ $mode == --emit-c-provider ]]; then output=("$tmp/rejected"); fi
        if "$booter" "$mode" "$1" "${output[@]}" > "$tmp/stdout" 2> "$tmp/log"; then
            echo "unexpected success in $mode for $1" >&2
            exit 1
        fi
        test ! -s "$tmp/stdout"
        test -z "$(ls -A "$tmp/rejected")"
        grep -F "${2:-error:}" "$tmp/log" >/dev/null || { cat "$tmp/log" >&2; exit 1; }
    done
}

check "$src/Destinations.cod" 41 42
check "$src/Void.cod" 10 20 30 5 10
check "$src/Guard.cod" 41
sed '/^proc miss/i proc leaf(at:UInt64) -> UInt64 { return at + 26:UInt64 }
s/effect return alternative(at)/effect return leaf(at)/' "$src/Guard.cod" > "$tmp/Named.cod"
check "$tmp/Named.cod" 41
check "$src/Split.cod" 41 0
check "$src/Reenter.cod" 41
check "$src/Restored.cod" 15 10 5 6 20 30 41 15 10 5 6 20 42
check "$src/Discard.cod" 20 10 42 20 45
check "$src/Interrupted.cod" 17
sed 's/return parser()/try { return {{ return parser() }} } finally { return 77:UInt64 }/' "$src/Guard.cod" > "$tmp/Finally.cod"
check "$tmp/Finally.cod" 77
check "$src/Replace.cod" 10 20 30 41 20 17

# Keep the two result checks independent.
for omit in supplier callback; do
    sed -e "/$omit()/d" -e 's/leaf() -> UInt64 { return 41:UInt64 }/leaf() -> bool { return false }/' \
        "$src/Destinations.cod" > "$tmp/WrongResult.cod"
    reject "$tmp/WrongResult.cod"
done
check "$old/Relay.cod" 21 42
check "$old/Scalar.cod" 7 9 2 7 42 42
check "$old/Failure.cod" 91 5 41 3 41 4 3 5 1
reject "$old/Capture.cod"
reject "$old/WrongSupply.cod"

# The main depth driver prints a marker on every entry. Wrap it before running.
"$booter" --check-declarations "$src/Bounce.cod"
"$booter" "$src/Bounce.cod" "$tmp/depth.o"
"$clang" -O1 "$tmp/depth.o" "$old/observe.c" -Wl,--wrap=printf "$runtime" -o "$tmp/depth"
(ulimit -s 512 && "$tmp/depth") | tee "$tmp/samples"
awk '
    NR > 4 || $1 != (NR <= 2 ? 41 : 17) || $2 != (NR % 2 ? "samples=22" : "samples=2000002") { exit 1 }
    $3 !~ /^span=[0-9]+$/ { exit 1 }
    NR % 2 { short = $3 }
    !(NR % 2) && $3 != short { exit 1 }
    END { if (NR != 4) exit 1 }
' "$tmp/samples"

moved() {
    local input=$1
    shift
    "$booter" "$input" "$tmp/move.o"
    "$clang" "$tmp/move.o" "$src/../../level-3/fixity-expressions/observe_move.c" \
        -Wl,--wrap=mremap "$runtime" -o "$tmp/move"
    "$tmp/move" > "$tmp/got"
    diff -u <(printf '%s\n' "$@" "$@") "$tmp/got"
}
check "$src/Region.cod" 15
sed 's/{ alternative() }/{ effect return alternative() }/' "$src/Region.cod" > "$tmp/Tail.cod"
check "$tmp/Tail.cod" 15
sed -e 's/defer { widen(item) }/widen(item);/' -e 's/effect return callback()/callback()/' \
    "$src/Late.cod" > "$tmp/Plain.cod"
for input in "$tmp/Plain.cod" "$src/Late.cod"; do
    check "$input" 7 15 15 7 15 15
    moved "$input" 7 'result region moved' 15 15
done
check "$src/Owners.cod" 41 41
moved "$src/Owners.cod" 'result region moved' 41
sed 's/{ effect return read(value) }/{{ effect return read(value) }}/' "$src/Owners.cod" > "$tmp/Inside.cod"
check "$tmp/Inside.cod" 116 116
moved "$tmp/Inside.cod" 'result region moved' 116
sed '/return enter/i\    val local <- 13:UInt64;
s/read(value)/read(local)/' "$src/Owners.cod" > "$tmp/Departing.cod"
reject "$tmp/Departing.cod" 'enter after cleanup'

check "$src/Active.cod" 41 42 99
check "$src/Required.cod" 41
sed '/effect @reject/d' "$src/Required.cod" > "$tmp/Absent.cod"
reject "$tmp/Absent.cod" 'no installed here symbol'
sed 's/return go()/return 41:UInt64/' "$tmp/Absent.cod" > "$tmp/Unused.cod"
check "$tmp/Unused.cod" 41
echo 'export here symbol @reject() -> ⊥;' > "$tmp/Other.cod"
sed '1i using symbol "./Other.cod" @reject as @other
s/effect @reject/effect @other/' "$src/Required.cod" > "$tmp/WrongSupply.cod"
reject "$tmp/WrongSupply.cod" 'WrongSupply.cod::@reject'
check "$src/../monad-action-mapping/__main__.cod" 1 10 41 10 0 1 10 41 10 0

check "$src/Mapping.cod" 2 1 3 5 1 1 2 2 0 0 99 99 2 1 2 6 0 1 99 99
manifest=$src/../../level-3/transfer-manifest
cp "$manifest/authoring/reject/Reject.cod" "$manifest/ManifestTokens.cod" "$tmp/"
sed 's|\./\.\./\.\./level-3/.*/|./|' "$src/Mapping.cod" > "$tmp/Mapping.cod"
sed '/effect @reject/d' "$tmp/Mapping.cod" > "$tmp/AbsentMap.cod"
sed 's/with Counting in G/from (@ctx, @reject) in G/' "$tmp/Mapping.cod" > "$tmp/WrongContract.cod"
mapper=$src/../../level-3/declarative/Map.cod
cp "$mapper" "$tmp/"
reject "$tmp/AbsentMap.cod" 'Reject.cod::@reject'
reject "$tmp/WrongContract.cod" 'operand does not match'
sed '/effect @ctx = p/d' "$tmp/Mapping.cod" > "$tmp/NoContext.cod"
reject "$tmp/NoContext.cod" 'supply is unproved'
sed 's/ extends Ordinary//' "$tmp/Mapping.cod" > "$tmp/Unproved.cod"
reject "$tmp/Unproved.cod" 'Operations.cod::Monad'
sed 's/Counting::action/const ref/' "$tmp/Mapping.cod" > "$tmp/Raw.cod"
reject "$tmp/Raw.cod" 'Operations.cod::Monad'
# Both supplies are live here. Neither can replace a missing permission,
# even if the caller never uses the constructed action.
for member in ctx reject; do
    sed '/^cap Counting/s/{.*}/{ using @'"$member"' }/
        /    Counting::action count/i\    effect @ctx = p; effect @reject = () => { return }
        /    action counted =/d;/    action empty =/d;/    val size <- utf8_size/,$d' "$tmp/Mapping.cod" > "$tmp/Idle.cod"
    sed -i 's/trial(text:const String in T, maximum:UInt64) -> void forall\[const owner T\]/trial(view p:Input[S,P], maximum:UInt64) -> void forall[const owner S, owner P]/' "$tmp/Idle.cod"
    echo '}' >> "$tmp/Idle.cod"
    reject "$tmp/Idle.cod" 'the cap omits a required symbol'
done

# Observe actual entries into the mapper, including the successful zero.
sed '1i func "C" entered(size:UInt64) -> void;
s/return size/entered(size); return size/' "$mapper" > "$tmp/Map.cod"
"$booter" --check-declarations "$tmp/Mapping.cod"
"$booter" --emit-c-provider "$tmp/Mapping.cod" "$tmp"
"$booter" "$tmp/Mapping.cod" "$tmp/map.o"
"$clang" -I"$tmp" "$tmp/map.o" "$src/mark.c" "$tmp/cod_providers.c" "$runtime" -o "$tmp/mapping"
"$tmp/mapping" > "$tmp/got"
diff -u <(printf '%s\n' 'mapped 2' 2 1 3 5 'mapped 0' 1 1 2 2 0 0 99 99 'mapped 4' 2 1 2 6 0 1 99 99) "$tmp/got"
