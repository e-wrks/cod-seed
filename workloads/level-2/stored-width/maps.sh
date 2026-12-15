#!/bin/bash
# Reuse the same held-slot and refusal observations for each map.
set -euo pipefail
compiler=${1:-build/checked/bin/cod-booter}
src=workloads/level-2/container-membership
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
check() {
    "$compiler" --check-declarations "$tmp/Prices.cod"
    "$compiler" "$tmp/Prices.cod" "$tmp/prices.o"
    .deps/llvm/bin/clang "$tmp/prices.o" workloads/level-3/fixity-expressions/observe_move.c \
        -Wl,--wrap=mremap build/lib/libcod-runtime.a -o "$tmp/prices"
    "$tmp/prices" > "$tmp/output"
    diff -u <(printf 'result region moved\n41\nresult region moved\n41\n') "$tmp/output"
}
reject() {
    sed "$1" "$tmp/Prices.cod" > "$tmp/Rejected.cod"
    if "$compiler" --check-declarations "$tmp/Rejected.cod" 2> "$tmp/diagnostic"; then exit 1; fi
    grep -q "Rejected.cod:$(grep -n "$2" "$tmp/Rejected.cod" | head -1 | cut -d: -f1):" "$tmp/diagnostic"
}
for map in dict tree_map; do
    for client in CheckSlots CheckTreeSlots; do
        cp "$src"/{Slots,WriteLabel}.cod "$tmp/"
        sed -e 's@containers/dict@containers@' -e "s/tree_map as Prices/$map as Prices/;s/dict as Prices/$map as Prices/" \
            -e 's/"F", 41:UInt64/"F", 41:UInt32/' "$src/$client.cod" > "$tmp/Prices.cod"
        check
        reject 's/41:UInt32/true/' '"F", true'
        reject 's/41:UInt32/41:Int64/' '"F", 41:Int64'
        if [[ $client == CheckTreeSlots ]]; then
            sed -i 's/value:UInt64/value:UInt32/' "$tmp/WriteLabel.cod"
            sed -i 's/"F", 0:UInt64/"F", 0:UInt32/' "$tmp/Prices.cod"
            check
            sed '/set_price(prices,/q' "$tmp/Prices.cod" > "$tmp/CallNarrow.cod"
            cat >> "$tmp/CallNarrow.cod" <<'EOF'
    return prices.len()
}
behave @print(exercise(32:UInt64));
EOF
            "$compiler" --check-declarations "$tmp/CallNarrow.cod"
            [[ $("$compiler" --run "$tmp/CallNarrow.cod") == 1 ]]
        fi
        sed -i 's/UInt64/UInt32/g' "$tmp"/{Slots,WriteLabel}.cod
        # A is the left child of F. In 32-bit storage the link follows F's value.
        sed -i -e 's/String,UInt64/String,UInt32/g;s/UInt64 in r/UInt32 in r/g' \
            -e 's/"F", 0:UInt64/"F", 0:UInt32/;s/slot != 0:UInt64/slot != 0:UInt32/;s/slot <- 37:UInt64/slot <- 37:UInt32/' \
            -e 's/amount + 0:UInt64/amount:UInt64/' \
            -e '/const ref prices =/a\    if (prices.contains("F")) return 10:UInt64;' \
            -e '/ptr held/i\    prices.put("A", 4294967295:UInt32);' \
            -e '/return case held/i\    if (!prices.remove("F") || prices.contains("F")) return 6:UInt64;\n    case view.lookup("A") of {\n        null -> { return 8:UInt64 };\n        ref neighbour:const UInt32 in r -> { if (neighbour != 4294967295:UInt32) return 9:UInt64 }\n    };' \
            "$tmp/Prices.cod"
        check
        reject 's/41:UInt32/41:UInt64/' '"F", 41:UInt64'
        reject '0,/amount:UInt64/s//(amount <- 0:UInt32):UInt64/' 'amount <-'
        echo "$map $client passed"
    done
done

# Keep the two construction contexts distinct with the narrow prices too.
cp workloads/level-2/bin-keys/{Bin,AsciiKeys,FirstFolded,FirstExact,ForwardTable,ExactWorld,FoldedWorld,Exact,FaultEqual}.cod "$tmp/"
sed -i 's/UInt64/UInt32/g' "$tmp/ForwardTable.cod"
sed -i 's/Bin,UInt64/Bin,UInt32/;s/3:UInt64);/3:UInt32);/;s/37:UInt64):void/37:UInt32):void/;s/UInt64 in bins/UInt32 in bins/;s/slot + 0:UInt64/slot:UInt64/' "$tmp"/{Exact,Folded}World.cod
for name in FirstExact FirstFolded; do
    "$compiler" --check-declarations "$tmp/$name.cod"
    "$compiler" --run "$tmp/$name.cod" > "$tmp/output"
    diff -u <(printf '41\n%.0s' 1 2 3 4) "$tmp/output"
done
