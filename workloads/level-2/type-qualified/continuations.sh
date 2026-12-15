#!/usr/bin/env bash
# Run the same written tariff calls against independent provider edits.
set -euo pipefail
tool=${1:-cod-booter}
here=$(cd "$(dirname "$0")" && pwd)
scratch=$(mktemp -d)
trap 'rm -r -- "$scratch"' EXIT
cp -R "$here/public" "$scratch/"
public=$scratch/public
co=$public/cooperative
parcel=$public/parcel
checkout=$parcel/checkout
checks=0

prices() {
    local source=$1
    shift
    "$tool" --check-declarations "$source.cod"
    "$tool" --run "$source.cod" >"$scratch/actual"
    printf '%s\n' "$@" | diff -u - "$scratch/actual"
    checks=$((checks + 2))
}

reject() {
    local source=$1 mode phrase
    shift
    for mode in --check-declarations --run; do
        if "$tool" "$mode" "$source.cod" >"$scratch/error" 2>&1; then
            echo "unexpected success for $source" >&2
            exit 1
        fi
        for phrase; do
            grep -Fq "$phrase" "$scratch/error" || { cat "$scratch/error" >&2; exit 1; }
        done
        checks=$((checks + 1))
    done
}

prices "$here/Tariff" 100 130 230 260
prices "$here/ChainDeparture" 130
reject "$here/BadSuccessor" 'a function cannot invoke a procedure'
prices "$co/SendParcel" 130
prices "$co/Quote" 100 130 230 260
prices "$co/Local" 330 490
prices "$co/Failure" 130
reject "$parcel/Winner" 'inconsistent order'
prices "$checkout/Joined" 230 230 230 230

# No concrete successor anywhere in the provider. Check the body even
# for an unused import, but require a target only on an actual demand.
sed -i '/^export type Parcel /d' "$co/Services.cod"
sed 's/Surcharge::minimum()/41:UInt64/' "$co/NoBase.cod" >"$co/Unused.cod"
sed 's/Handling as/BaseRate as/' "$co/NoBase.cod" >"$co/Base.cod"
prices "$co/Unused" 41
prices "$co/Base" 100
for name in Handling HandlingOnly; do
    sed "s/Handling as/$name as/" "$co/NoBase.cod" >"$co/Demand.cod"
    reject "$co/Demand" '3:26: error: no successor' 'qualifier Surcharge resolves to' "Services.cod::$name"
done
cp "$co/Services.cod" "$scratch/valid"
sed -i 's/+ 30/+ true/' "$co/Services.cod"
reject "$co/Unused" 'Services.cod:7:' 'operand checking failed'
cp "$scratch/valid" "$co/Services.cod"

prices "$checkout/FirstPacked" 130 130 200 200
sed -i 's/return T::minimum()/return T::minimum() + 1:UInt64/' "$checkout/Checkout.cod"
prices "$checkout/FirstPacked" 131 131 201 201
sed -i 's/+ 1:UInt64/+ T::minimum()/' "$checkout/Checkout.cod"
prices "$checkout/FirstPacked" 260 260 400 400
prices "$checkout/FirstTimed" 400 400 260 260

# Only the two adapters and the bound import change. Each order sees
# the same concrete shipment and original cooperative declarations.
sed -i 's|/Rates.cod|/cooperative/Rates.cod|' "$parcel"/{Handling,Peak}.cod "$checkout/Checkout.cod"
prices "$parcel/Both" 230 230
prices "$parcel/Reverse" 260 260
prices "$checkout/FirstPacked" 460 460 520 520
prices "$checkout/FirstTimed" 520 520 460 460
sed -i 's/ + T::minimum()//' "$checkout/Checkout.cod"
prices "$checkout/FirstPacked" 230 230 260 260
prices "$checkout/FirstTimed" 260 260 230 230

# Force opposite orders in one graph independently of specialization.
for side in Both Reverse; do
    head -n 2 "$parcel/$side.cod" >"$parcel/Read$side.cod"
    echo "export func read$side() -> UInt64 { return Packed::minimum() }" >>"$parcel/Read$side.cod"
done
cat >"$parcel/Orders.cod" <<'EOF'
using "./ReadBoth.cod" readBoth
using "./ReadReverse.cod" readReverse
using symbol "std:io" @print;
behave @print(readBoth());
behave @print(readReverse());
behave @print(readBoth());
EOF
prices "$parcel/Orders" 230 260 230
sed -i '1{h;d;};2G' "$parcel/Orders.cod"
prices "$parcel/Orders" 230 260 230
sed -i '/^export func separate/,$d' "$co/Rates.cod"
prices "$co/Quote" 100 130 230 260
sed -i '/^export type HolidayParcel/d;/^export type PeakWithHandling/d' "$co/Rates.cod"
prices "$parcel/Orders" 230 260 230
sed -i 's/+ 30/+ fee()/; $a func fee() -> UInt64 { return 30:UInt64 }' "$co/Rates.cod"
prices "$parcel/Orders" 230 260 230

cp "$here/public/cooperative/Rates.cod" "$co/Rates.cod"
sed -i 's/export func Peak::/func Peak::/' "$co/Rates.cod"
prices "$co/Local" 330 490
reject "$co/Quote" 'Quote.cod:5:39: error:'
reject "$parcel/Both" 'Both.cod:4:23: error:'
reject "$checkout/FirstPacked" 'BothPrices.cod:14:19: error:'

# Unwind the provider, the foreign successor and the initiating call.
# A failed assignment leaves 41, the catch adds 10 and the cleanup adds 1.
cp "$co/Chain.cod" "$co/Rates.cod"
head -n 2 "$parcel/Both.cod" >"$parcel/Caught.cod"
cat >>"$parcel/Caught.cod" <<'EOF'
using "std:exceptions" IndexOutOfBoundsError
using symbol "std:io" @print;
proc check() -> UInt64 {
    val total <- 41:UInt64;
    val cleanup <- 0:UInt64;
    try {{
        (total <- Packed::minimum()):void
    }} catch (failure:const IndexOutOfBoundsError) {
        (total <- total + 10:UInt64):void
    } finally {
        (cleanup <- cleanup + 1:UInt64):void
    };
    return total + cleanup
}
behave @print(check());
EOF
prices "$parcel/Caught" 52
sed -i 's/return T::minimum()/return T::minimum() + T::minimum()/' "$checkout/Checkout.cod"
sed -e '3i using "./checkout/Checkout.cod" publish\nregion Scale { marker:UInt64 }' \
    -e '/val total/i\    own region storage:Scale <- make region { marker <- 1:UInt64 };\n    const ref order = make Packed in storage { grams <- 10:UInt64 };' \
    -e 's/Packed::minimum()/publish(order)/' "$parcel/Caught.cod" >"$parcel/Repeated.cod"
prices "$parcel/Repeated" 52
# The first departure must suppress the second operand in either order.
sed -i 's|T::minimum() + T::minimum()|T::minimum() + (1:UInt64 / 0:UInt64)|' "$checkout/Checkout.cod"
prices "$parcel/Repeated" 52
sed -i 's|T::minimum() + (1:UInt64 / 0:UInt64)|(1:UInt64 / 0:UInt64) + T::minimum()|' "$checkout/Checkout.cod"
"$tool" --check-declarations "$parcel/Repeated.cod"
status=0
"$tool" --run "$parcel/Repeated.cod" >"$scratch/error" 2>&1 || status=$?
test "$status" = 70
grep -q 'Checkout.cod: byte .*: division by zero' "$scratch/error"
checks=$((checks + 2))

# Also check lexical defer when no arithmetic can depart in the method.
sed -i 's/ + 30//' "$co/Rates.cod"
sed -e '/try {{/a\        defer { (cleanup <- cleanup + 1:UInt64):void };' \
    -e '/} finally {/,/^    };/c\    };' "$parcel/Caught.cod" >"$parcel/Deferred.cod"
prices "$parcel/Deferred" 52

# A previously exhausted open body acquires its first valid successor
# in the importing record order.
sed -i 's|cooperative/Rates.cod|cooperative/Services.cod|' "$parcel"/{Handling,Peak}.cod
sed -i 's/Peak/BaseRate/g' "$parcel/Peak.cod"
prices "$parcel/Both" 130 130
printf '%s qualified continuation checks passed\n' "$checks"
