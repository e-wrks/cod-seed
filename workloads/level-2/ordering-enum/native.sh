#!/usr/bin/env bash
# Run from the repository root. Each CoD command must call the C implementation.
set -euo pipefail
suite=workloads/level-2/ordering-enum
build=${BUILD:-build}
seed=$build/bin/cod-seed
runtime=$build/lib/libcod-runtime.a
clang=.deps/llvm/bin/clang
if (( $# == 0 )); then set -- "$build/bin/cod-booter" "$build/checked/bin/cod-booter"; fi
booters=("$@")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp"/{provider,seed}
cp "$suite/Order.cod" "$tmp/"
main=$tmp/__main__.cod
impl=$tmp/native.c
commands=0
failed_calls=0
observers=0
negative=0

execute() {
    local mode=$1 status=0
    shift
    "$@" > "$tmp/output" 2> "$tmp/error" || status=$?
    if [[ $mode == failure ]]; then
        test "$status" = 70
        test ! -s "$tmp/output"
        grep -Fq 'invalid native provider status' "$tmp/error"
        return
    fi
    if [[ $status != 0 || -s $tmp/error ]]; then cat "$tmp/error" >&2; exit 1; fi
    if [[ $mode == entry ]]; then
        test ! -s "$tmp/output"
    else
        diff -u <(echo 41) "$tmp/output"
    fi
}

link_run() {
    local program=$1 dir=$2 mode=$3
    "$clang" -I"$dir" "$program" "$dir/cod_providers.c" "$impl" "$runtime" -o "$tmp/run"
    execute "$mode" "$tmp/run"
}

compare() {
    local compiler ext mode=${1:-command}
    "$seed" --translate "$main" --emit-llvm "$tmp/result.ll" --emit-c-provider "$tmp/seed"
    link_run "$tmp/result.ll" "$tmp/seed" "$mode"
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$main"
        rm -f "$tmp/provider"/cod_providers.{h,c}
        "$compiler" --emit-c-provider "$main" "$tmp/provider"
        for ext in h c; do cmp "$tmp"/{seed,provider}/cod_providers."$ext"; done
        "$compiler" "$main" "$tmp/result.o"
        link_run "$tmp/result.o" "$tmp/provider" "$mode"
        if [[ $mode == entry ]]; then continue; fi
        execute "$mode" "$compiler" --run "$main" "$impl"
    done
    case $mode in
        command) commands=$((commands + 1)) ;;
        failure) failed_calls=$((failed_calls + 1)) ;;
    esac
}

# Exercise the generated adapter directly, including inputs a typed CoD
# caller cannot supply and failed transfers that must leave 41 untouched.
observe() {
    "$clang" -DCHECK_BOUNDARY -I"$tmp/provider" "$tmp/provider/cod_providers.c" "$impl" -o "$tmp/observe"
    "$tmp/observe"
    observers=$((observers + 1))
}

reject() {
    local compiler mode status
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider object --run; do
            case $mode in
                --check-declarations) args=("$mode" "$main") ;;
                --emit-c-provider) args=("$mode" "$main" "$tmp/provider") ;;
                object) args=("$main" "$tmp/wrong.o") ;;
                --run) args=("$mode" "$main" "$impl") ;;
            esac
            rm -f "$tmp/wrong.o" "$tmp/provider"/cod_providers.{h,c}
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if [[ $status != 1 && $status != 8 ]] || ! grep -Fq "$main:4:" "$tmp/log" ||
               ! grep -Fq "$1" "$tmp/log" ||
               [[ -e $tmp/wrong.o || -e $tmp/provider/cod_providers.c ]]; then
                cat "$main" "$tmp/log" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

for width in 8 32 64; do
    case $width in
        8) low=-128; high=127 ;;
        32) low=-2147483648; high=2147483647 ;;
        64) low=-9223372036854775808; high=9223372036854775807 ;;
    esac
    sed "s/Int32/Int$width/;s/-2147483648/$low/;s/2147483647/$high/" "$suite/Mark.cod" > "$tmp/Mark.cod"
    code=int${width}_t
    # Only the argument crosses as an enum. The result is ordinary UInt64.
    sed 's/) -> Mark;/) -> UInt64;/;s/(Negative:Mark)/41:UInt64/' "$suite/Provider.cod" > "$main"
    cat > "$impl" <<C
#include "cod_providers.h"
cod_native_status cod_native_roundtrip_impl($code value, uint64_t *result) {
    *result = value == -1 ? 41 : 0;
    return COD_NATIVE_OK;
}
C
    compare
    # The same signed word as a raw input is an independent control.
    if [[ $width != 8 ]]; then
        sed -i "s/value:Mark/value:Int$width/;s/Again:Mark/-1:Int$width/" "$main"
        compare
    fi

    # No ordinary inputs. Keep a CoD wrapper so its return needs a proved domain.
    cat > "$main" <<'COD'
using "./Mark.cod" Mark {..};
using symbol "std:io" @print;
func "C" roundtrip() -> Mark;
func reply() -> Mark { return roundtrip() }
behave @print(if (reply() == (Negative:Mark)) { 41:UInt64 } else { 0:UInt64 });
COD
    cat > "$impl" <<C
#include "cod_providers.h"
cod_native_status cod_native_roundtrip_impl($code *result) {
    *result = -1;
    return COD_NATIVE_OK;
}
C
    compare

    # Exercise the caller with a selected domain, a local declaration,
    # then a separately published operation over the original domain.
    {
        echo "#define CODE_TYPE $code"
        echo "#define CODE_MIN INT${width}_MIN"
        echo "#define CODE_MAX INT${width}_MAX"
        cat "$suite/roundtrip.c"
    } > "$impl"
    cp "$suite/Provider.cod" "$main"
    compare
    observe
    # A bad reply and a transport failure both prevent the comparison and print.
    sed 's/Again:Mark/Zero:Mark/' "$suite/Provider.cod" > "$main"
    compare failure
    cp "$suite/Provider.cod" "$main"
    sed -i 's/status transport = COD_NATIVE_OK/status transport = COD_NATIVE_FAILURE/' "$impl"
    compare failure
    sed -i 's/status transport = COD_NATIVE_FAILURE/status transport = COD_NATIVE_OK/' "$impl"
    for endpoint in Low High; do
        sed "s/Again:Mark/$endpoint:Mark/;s/Negative:Mark/$endpoint:Mark/" "$suite/Provider.cod" > "$main"
        compare
    done
    { cat "$tmp/Mark.cod"; tail -n +2 "$suite/Provider.cod"; } > "$main"
    compare
    sed -n '1p;2s/^/export /p' "$suite/Provider.cod" > "$tmp/Call.cod"
    cat > "$main" <<'COD'
using "./Mark.cod" Mark {..};
using "./Call.cod" roundtrip as echo_mark;
using symbol "std:io" @print;
func again(value:Mark) -> Mark { return echo_mark(value) }
behave @print(if (again(Again:Mark) == (Negative:Mark)) { 41:UInt64 } else { 0:UInt64 });
COD
    compare

    # Equal backing and identical codes cannot satisfy the original signature.
    sed "s/Mark/Other/" "$tmp/Mark.cod" > "$tmp/Other.cod"
    cat > "$main" <<'COD'
using "./Mark.cod" Mark;
using "./Other.cod" Other;
func "C" roundtrip(value:Mark) -> Mark;
func wrong(value:Other) -> Mark { return roundtrip(value) }
COD
    reject "required type"
    sed -i 's/wrong(value:Other) -> Mark/wrong(value:Mark) -> Other/' "$main"
    reject "required return type"
done

# A single signed byte travels both ways.
sed 's/Mark.cod/Order.cod/;s/Mark/Ordering/g;s/Again/Before/g;s/Negative/LT/g' "$suite/Provider.cod" > "$main"
{ echo '#define CODE_TYPE int8_t'; cat "$suite/roundtrip.c"; } > "$impl"
compare

# Both arguments have exactly the same eight bits. The attributes on each
# parameter and on its corresponding call operand must agree.
cp "$suite/Bytes.cod" "$main"
cp "$suite/bytes.c" "$impl"
compare
grep -Fq 'call i32 @cod_native_roundtrip_call(i8 signext -1, i8 zeroext -1,' "$tmp/result.ll"
grep -Fq 'declare i32 @cod_native_roundtrip_call(i8 signext, i8 zeroext,' "$tmp/result.ll"
# Reverse the direction, passing the same bytes from C to CoD.
cp "$suite/Entry.cod" "$main"
cp "$suite/entry.c" "$impl"
compare entry
grep -Fq 'define void @cod_native_order_back_entry_body(i8 signext' "$tmp/result.ll"
printf '%d linked commands, %d failed calls, one C entry, %d C boundary observers and %d domain rejections across %d booter(s)\n' \
    "$commands" "$failed_calls" "$observers" "$negative" "${#booters[@]}"
