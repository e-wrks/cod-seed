#!/usr/bin/env bash
# Compare the same computation on each side of an import and across super.
set -euo pipefail
tool=${1:-build/checked/bin/cod-booter}
here=$(dirname "$(realpath "$0")")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp/out"
cp -R "$here/public" "$tmp/"
co=$tmp/public/cooperative
parcel=$tmp/public/parcel
sed -i 's|/Rates.cod|/cooperative/Rates.cod|' "$parcel"/{Handling,Peak}.cod
checks=0

# Standalone and provider checking must make the same decision as hosting.
check() {
    local source=$parcel/$1.cod
    shift
    "$tool" --check-declarations "$source"
    rm -f "$tmp/out"/cod_providers.{h,c}
    "$tool" --emit-c-provider "$source" "$tmp/out"
    test -s "$tmp/out/cod_providers.h" && test -s "$tmp/out/cod_providers.c" || exit 1
    local status=0
    "$tool" --run "$source" >"$tmp/outcome" 2>"$tmp/diagnostic" || status=$?
    if [[ $scenario == overflow ]]; then
        local file=$1 offset
        shift
        offset=$(LC_ALL=C grep -boF '+ 30' "$file" | cut -d: -f1)
        test "$status" = 70
        diff -u <(echo "$file: byte $offset: u64 addition overflow") "$tmp/diagnostic"
    else
        test "$status" = 0 && test ! -s "$tmp/diagnostic" || { cat "$tmp/diagnostic"; exit 1; }
    fi
    diff -u <(printf '%s\n' "$@") "$tmp/outcome"
    checks=$((checks + 3))
}

client() {
    local name=$1 expr=$2
    if [[ $name == Deferred ]]; then
        head -n 2 "$parcel/Both.cod"
    else
        echo 'using "./Fees.cod" { amount, fee }'
    fi
    cat <<COD
using "std:exceptions" IndexOutOfBoundsError
using symbol "std:io" @print;
proc check() -> UInt64 {
    val total <- 41:UInt64;
    val cleanup <- 0:UInt64;
    try {{
        defer { behave @print(1:UInt64); (cleanup <- cleanup + 1:UInt64):void };
        (total <- $expr):void
    }} catch (failure:const IndexOutOfBoundsError) {
        behave @print(2:UInt64);
        (total <- total + 10:UInt64):void
    };
    return total + cleanup
}
behave @print(check());
COD
}

run_cases() {
    local name=$1 expr=$2 provider=$3
    client "$name" "$expr" >"$parcel/$name.cod"
    sed -e "/^proc check/i proc forward() -> UInt64 {\n    defer { behave @print(4:UInt64) }\n    return $expr\n}" \
        -e '/^        defer/i\        defer { behave @print(3:UInt64) }' \
        -e "/(total <- $expr)/s/(total <- .*):void/(total <- forward()):void/" \
        "$parcel/$name.cod" >"$parcel/Nested$name.cod"
    # finally observes the handler after a catch. A block defer runs before it.
    sed -e '/^        defer/d' \
        -e '/^    };/i\    } finally { behave @print(1:UInt64); (cleanup <- cleanup + 1:UInt64):void' \
        "$parcel/$name.cod" >"$parcel/Finally$name.cod"
    case $scenario in
        success)
            check "$name" 1 231
            check "Nested$name" 4 1 3 231
            check "Finally$name" 1 231 ;;
        bounds)
            check "$name" 1 2 52
            check "Nested$name" 4 1 3 2 52
            check "Finally$name" 2 1 52 ;;
        overflow)
            check "$name" "$provider" 1
            if [[ $name == Caller ]]; then provider=$parcel/NestedCaller.cod; fi
            check "Nested$name" "$provider" 4 1 3
            if [[ $name == Caller ]]; then provider=$parcel/FinallyCaller.cod; fi
            check "Finally$name" "$provider" 1 ;;
    esac
}

for scenario in success overflow bounds; do
    case $scenario in
        success) body='return 200:UInt64' ;;
        overflow) body='return 18446744073709551615:UInt64' ;;
        bounds) body='utf8_byte("a", 1:UInt64):void; return 200:UInt64' ;;
    esac
    sed "s/utf8_byte(.*return 200:UInt64/$body/" "$co/Chain.cod" >"$co/Rates.cod"
    cat >"$parcel/Fees.cod" <<COD
using "std:text-storage" utf8_byte
export func fee() -> UInt64 { $body }
export func amount() -> UInt64 { return fee() + 30:UInt64 }
COD
    run_cases Deferred 'Packed::minimum()' "$co/Rates.cod"
    run_cases Imported 'amount()' "$parcel/Fees.cod"
    run_cases Caller 'fee() + 30:UInt64' "$parcel/Caller.cod"
done

# A saved invocation uses a different drain. Retain the located profile
# limit even when there is a proved block between it and the call.
sed -e '1,2c using "./../cooperative/Rates.cod" HolidayParcel' \
    -e 's/Packed::minimum()/HolidayParcel::minimum()/' "$parcel/Deferred.cod" >"$parcel/Provider.cod"
for name in Imported Provider Deferred; do
    sed -e '/^proc check/i proc log() -> void { behave @print(8:UInt64) }' \
        -e '/^        defer/i\        defer log();' "$parcel/$name.cod" >"$parcel/Saved.cod"
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$parcel/Saved.cod")
        if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/out"); fi
        status=0
        "$tool" "${args[@]}" >"$tmp/log" 2>&1 || status=$?
        [[ $status == 1 || $status == 8 ]]
        grep -Eq 'Saved.cod:[0-9]+:19: error: completion checking failed \(code 21\)' "$tmp/log" ||
            { cat "$tmp/log"; exit 1; }
        checks=$((checks + 1))
    done
done

# Change only the forwarding method. No arithmetic remains on this path.
sed -i 's/ + 30//' "$co/Rates.cod"
check Deferred 1 2 52
check Saved 1 8 2 52
printf '%s arithmetic cleanup checks passed\n' "$checks"
