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

# Preparation prints 7. At drain time the block prints 1, then log must
# see the saved 8 even though the source binding now contains 9.
saved() {
    local name=$1 provider=$2
    sed -e '/^proc check/i proc log(n:UInt64) -> void { behave @print(n) }\nproc take(n:UInt64) -> UInt64 { behave @print(7:UInt64); return n }' \
        -e '/^        defer/i\        val tag <- 8:UInt64;\n        defer log(take(tag));\n        (tag <- 9:UInt64):void;' \
        "$parcel/$name.cod" >"$parcel/Saved$name.cod"
    case $scenario in
        success) check "Saved$name" 7 1 8 231 ;;
        bounds) check "Saved$name" 7 1 8 2 52 ;;
        overflow) check "Saved$name" "$provider" 7 1 8 ;;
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
    sed -e '1,2c using "./../cooperative/Rates.cod" HolidayParcel' \
        -e 's/Packed::minimum()/HolidayParcel::minimum()/' "$parcel/Deferred.cod" >"$parcel/Provider.cod"
    saved Imported "$parcel/Fees.cod"
    saved Provider "$co/Rates.cod"
    saved Deferred "$co/Rates.cod"
    saved Caller "$parcel/SavedCaller.cod"

    # With the order reversed the block runs after log. A second saved
    # invocation must keep its own argument and run before both of them.
    sed -e '/^        val tag/i\        defer { behave @print(1:UInt64); (cleanup <- cleanup + 1:UInt64):void };' \
        -e '/^        defer {/c\        defer log(tag);' "$parcel/SavedDeferred.cod" >"$parcel/Reverse.cod"

    # The inner saved argument must not share the outer registration.
    sed -e '/^proc check/i proc forward() -> UInt64 { defer log(4:UInt64); return Packed::minimum() }' \
        -e 's/(total <- Packed::minimum()):void/(total <- forward()):void/' \
        "$parcel/SavedDeferred.cod" >"$parcel/Forward.cod"

    # The amount itself can depart while preparing a later registration.
    # Only the earlier log(6) is active on that edge.
    sed -e '/^        val tag/i\        defer log(6:UInt64);' \
        -e 's/log(take(tag))/log(take(amount()))/' "$parcel/SavedImported.cod" >"$parcel/AmountInput.cod"

    # A failure in log itself reaches the deferred failure queue. Only the
    # successful assignment has installed 230 when this handler runs.
    sed -e '1i using "std:text-storage" utf8_byte' \
        -e 's/IndexOutOfBoundsError/UnhandledDeferError/g' \
        -e '/^proc log/s/behave @print(n)/behave @print(n); utf8_byte("x", 1:UInt64):void/' \
        "$parcel/SavedDeferred.cod" >"$parcel/Queued.cod"
    case $scenario in
        success)
            check Reverse 7 9 8 1 231
            check Forward 7 4 1 8 231
            check Queued 7 1 8 2 241
            check AmountInput 7 1 230 6 231 ;;
        bounds)
            check Reverse 7 9 8 1 2 52
            check Forward 7 4 1 8 2 52
            check Queued 7 1 8 2 52
            check AmountInput 6 2 51 ;;
        overflow)
            check Reverse "$co/Rates.cod" 7 9 8 1
            check Forward "$co/Rates.cod" 7 4 1 8
            check Queued "$co/Rates.cod" 7 1 8
            check AmountInput "$parcel/Fees.cod" 6 ;;
    esac
done

# The second preparation fails before registration. Both earlier actions
# remain live. The body must never reach either the update or the tariff.
sed -e '1i using "std:text-storage" utf8_byte' \
    -e '/^proc take/s/return n/utf8_byte("x", 1:UInt64):void; return n/' \
    -e '/^        val tag/i\        defer log(6:UInt64);' \
    -e '/^        defer log(tag)/c\        behave @print(99:UInt64);' \
    "$parcel/Reverse.cod" >"$parcel/FailedPreparation.cod"
check FailedPreparation 7 6 1 2 52

# Preserve the original niladic cases with the addition in place.
for name in Imported Provider Deferred; do
    sed -e '/^proc check/i proc log() -> void { behave @print(8:UInt64) }' \
        -e '/^        defer/i\        defer log();' "$parcel/$name.cod" >"$parcel/Saved.cod"
    check Saved 1 8 2 52
done

# A supported suffix cannot hide an earlier unproved drain.
for action in 'for (i in 0:UInt64 .. 2:UInt64) { defer log(i) }' \
              'defer catch (err:const IndexOutOfBoundsError) { behave @print(3:UInt64) }'; do
    sed "/^        val tag/i\\        $action;" "$parcel/SavedDeferred.cod" >"$parcel/Unsupported.cod"
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$parcel/Unsupported.cod")
        if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/out"); fi
        status=0
        "$tool" "${args[@]}" >"$tmp/log" 2>&1 || status=$?
        [[ $status == 1 || $status == 8 ]]
        grep -Fq 'Unsupported.cod:16:19: error: completion checking failed (code 21)' "$tmp/log" ||
            { cat "$tmp/log"; exit 1; }
        checks=$((checks + 1))
    done
done

# The no-addition control still takes the same bounds route.
sed -i 's/ + 30//' "$co/Rates.cod"
check Deferred 1 2 52
check SavedDeferred 7 1 8 2 52
printf '%s arithmetic cleanup checks passed\n' "$checks"
