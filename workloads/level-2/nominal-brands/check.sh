#!/usr/bin/env bash
# Run from the repository root. Keep the installed opaque workloads intact.
set -euo pipefail
compiler=${1:-build/bin/cod-booter}
root=workloads/level-2
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
d=$tmp/nominal-brands
stock=$tmp/bin-keys
cp -R "$root"/{nominal-brands,bin-keys,knowhow} "$tmp"
sed 's|./Traits.cod|containers/interfaces|' "$root/booter-cli/public-cursor/Traversal.cod" >"$d/Traversal.cod"
checks=0
run_case() {
    local file=$1 expected=$2 output
    "$compiler" --check-declarations "$file"
    output=$("$compiler" --run "$file")
    if [[ ${output//$'\n'/ } != "$expected" ]]; then
        printf '%s expected %s, got %s\n' "$file" "$expected" "$output" >&2
        exit 1
    fi
    checks=$((checks+2))
}
reject() {
    local file=$1 reason=$2 site=${3:-$1} status output mode
    for mode in --check-declarations --run; do
        status=0
        output=$("$compiler" "$mode" "$file" 2>&1) || status=$?
        if [[ $status != 1 && $status != 2 && ! ( $status == 8 && $mode == --check-declarations && $file == */WrongNominal.cod ) ]] || [[ $output != *"$site:"*"error: $reason"* ]]; then
            printf 'unexpected %s result (%s) for %s\n%s\n' "$mode" "$status" "$file" "$output" >&2
            exit 1
        fi
        checks=$((checks+1))
    done
}

# Selection in one sibling, then publication from an adapter or the source.
reject "$d/Total.cod" "operand checking failed (code 11)"
sed '1iusing "containers/interfaces" UInt64' "$d/Total.cod" >"$d/Here.cod"
run_case "$d/Here.cod" 16
sed 's|using "./PlainRow.cod" Row as Seat|type Seat =: UInt64;|' "$d/Here.cod" >"$d/Local.cod"
run_case "$d/Local.cod" 16
sed '1iusing "./../knowhow/capabilities/HashOf.cod" hash_of
s/row.hash()/hash_of(row)/' "$d/Total.cod" >"$d/Bound.cod"
run_case "$d/Bound.cod" 16
sed 's|using "./PlainRow.cod" Row as Seat|type Seat =: UInt64;|' "$d/Bound.cod" >"$d/LocalBound.cod"
run_case "$d/LocalBound.cod" 16
sed 's/func key/export func key/; /val row/,$d' "$d/Total.cod" >"$d/Plain.cod"
sed '1iusing "containers/interfaces" UInt64' "$d/Plain.cod" >"$d/Selected.cod"
for order in "Selected Plain" "Plain Selected"; do
    {
        for name in $order; do echo "using \"./$name.cod\" key as key$name"; done
        sed 's/row.hash()/keySelected(row) + keyPlain(row)/' "$d/Total.cod"
    } >"$d/Siblings.cod"
    reject "$d/Siblings.cod" "operand checking failed (code 11)" "$d/Plain.cod"
done
printf 'using "./PlainRow.cod" Row\nusing "containers/interfaces" UInt64\nexport Row;\n' >"$d/Adapter.cod"
sed 's/PlainRow/Adapter/' "$d/Total.cod" >"$d/Imported.cod"
run_case "$d/Imported.cod" 16
# The two hash methods belong to independent views. Bringing both
# into one Row interpretation is a conflict, including without a call.
sed 's|containers/interfaces|./OtherHash.cod|' "$d/Adapter.cod" >"$d/Rival.cod"
for order in "Adapter Rival" "Rival Adapter"; do
    for name in $order; do echo "using \"./$name.cod\" Row as From$name"; done >"$d/Conflict.cod"
    reject "$d/Conflict.cod" "selected integer views define conflicting members"
done
sed -i '1iusing "containers/interfaces" UInt64' "$d/PlainRow.cod"
run_case "$d/Total.cod" 16
echo 'using "./PlainRow.cod" Row as Place; export Place;' >"$d/Adapter.cod"
sed -i 's/ Row as/ Place as/' "$d/Imported.cod"
run_case "$d/Imported.cod" 16

for order in first last; do
    if [[ $order == first ]]; then
        sed '1iusing "./OtherHash.cod" UInt64' "$d/Total.cod"
    else
        sed '1ausing "./OtherHash.cod" UInt64' "$d/Total.cod"
    fi >"$d/Clash.cod"
    reject "$d/Clash.cod" "selected integer views define conflicting members"
done
cat >"$d/OtherRow.cod" <<'END'
using "./OtherHash.cod" UInt64
export type Seat =: UInt64;
END
cat >"$d/Separate.cod" <<'END'
using "./PlainRow.cod" Row
using "./OtherRow.cod" Seat
using symbol "std:io" @print;
func key(row:Row, seat:Seat) -> UInt64 { return row.hash() + seat.hash() }
val row <- 7:Row + 9:Row;
behave @print(key(row, 7:Seat));
END
run_case "$d/Separate.cod" 113
sed 's/OtherRow.cod" Seat/Adapter.cod" Place as Seat/;1iusing "containers/interfaces" UInt64' "$d/Separate.cod" >"$d/Repeat.cod"
run_case "$d/Repeat.cod" 23

# The published String view provides both the relation and its method.
run_case "$d/Traverse.cod" '2 2'
run_case "$d/ExactStock.cod" 2
sed '/table.put/s/:UInt64//g' "$d/ExactStock.cod" >"$d/Bare.cod"
run_case "$d/Bare.cod" 2
sed 's/Code,UInt64/String,UInt64/; s/:Code//g' "$d/Bare.cod" >"$d/Text.cod"
run_case "$d/Text.cod" 2
# Read back the maximum. It must not default to a byte or a signed word.
sed '1i default UInt8;
    s/, 3);/, (18446744073709551615));/
    s/latest != 3:UInt64/latest != 18446744073709551615:UInt64/' "$d/Text.cod" >"$d/Maximum.cod"
run_case "$d/Maximum.cod" 2
run_case "$d/Standard.cod" 41
run_case "$d/Pair.cod" 41
run_case "$d/Bounded.cod" 41
sed 's/Bytes.cod/AnyText.cod/;1iusing "string" String
s/"ab"/""/' "$d/Pair.cod" >"$d/Both.cod"
run_case "$d/Both.cod" 41
sed '/using "string" String/d' "$d/Both.cod" >"$d/NoIterable.cod"
reject "$d/NoIterable.cod" "no selected knowhow"
sed 's/AnyText.cod/Bytes.cod/' "$d/Bounded.cod" >"$d/Mixed.cod"
reject "$d/Mixed.cod" "no selected knowhow"
echo 'export type Badge =: String;' >"$d/Other.cod"
sed '1iusing "./Other.cod" Badge
s/b:const Code/b:const Badge/;s/, "A":Code/, "A":Badge/;s/, "ab":Code/, "ab":Badge/' "$d/Pair.cod" >"$d/Two.cod"
reject "$d/Two.cod" "no selected knowhow"
sed 's/export type/export data/' "$d/Base.cod" >"$d/Opaque.cod"
sed 's/Base.cod/Opaque.cod/' "$d/Pair.cod" >"$d/Hidden.cod"
reject "$d/Hidden.cod" "no selected knowhow"

# Execute the selected body, including its procedure kind and exits.
sed '/^import/ausing symbol "std:io" @print
s/export func/export proc/; /return utf8/i\        behave @print(17:UInt64);
' "$d/Bytes.cod" >"$d/Effect.cod"
sed 's/Bytes.cod/Effect.cod/' "$d/Pair.cod" >"$d/BadKind.cod"
reject "$d/BadKind.cod" "a function cannot invoke a procedure"
sed 's/func same/proc same/' "$d/BadKind.cod" >"$d/Seen.cod"
run_case "$d/Seen.cod" '17 17 41'
sed 's/utf8_size(a) == utf8_size(b)/utf8_byte(a, 9:UInt64) == utf8_byte(b, 0:UInt64)/;s/utf8_size/utf8_byte/' "$d/Bytes.cod" >"$d/Fail.cod"
sed '1iusing "std:exceptions" IndexOutOfBoundsError
s/Bytes.cod/Fail.cod/;s/return cross_eq(a,b)/try { return cross_eq(a,b) } catch (err:const IndexOutOfBoundsError) { return true }/
s/ \&\& !same("A":Code, "ab":Code)//' "$d/Pair.cod" >"$d/Caught.cod"
run_case "$d/Caught.cod" 41

# Repeat demands in a private declaring module. Exporting the brand
# must not affect what the declaring module can use.
run_case "$d/Render.cod" '65 4 3'
run_case "$d/Hash.cod" 41
for prefix in '' 'export '; do
    for name in Render Hash Standard Pair ExactStock; do
        sed "1c${prefix}type Code =: String;" "$d/$name.cod" >"$d/Here$name.cod"
    done
    run_case "$d/HereRender.cod" '65 4 3'
    run_case "$d/HereHash.cod" 41
    run_case "$d/HereStandard.cod" 41
    run_case "$d/HerePair.cod" 41
    run_case "$d/HereExactStock.cod" 2
    sed "1c${prefix}type Code =: String;\nusing \"string\" String" "$d/Traverse.cod" >"$d/HereTraverse.cod"
    run_case "$d/HereTraverse.cod" '2 2'
done
# Keep direct selection distinct from the implementation in a bound.
sed '1ctype Alias = Code; type Code =: String;
    /interfaces/d; s/const Code/const Alias/; s/code.hash()/hash_of(code:String)/' "$d/Hash.cod" >"$d/BoundHash.cod"
run_case "$d/BoundHash.cod" 41
sed 's/hash_of(code:String)/code.hash()/' "$d/BoundHash.cod" >"$d/NoHash.cod"
reject "$d/NoHash.cod" "operand checking failed (code 11)"
sed '1cdata Code =: String;' "$d/Hash.cod" >"$d/NoDerivation.cod"
reject "$d/NoDerivation.cod" "operand checking failed (code 11)"
sed '1cdata Code =: String;' "$d/Pair.cod" >"$d/NoBlock.cod"
reject "$d/NoBlock.cod" "no selected knowhow"
sed 's|using "./Base.cod" Code|type Code =: String;|' "$d/Two.cod" >"$d/TwoOrigins.cod"
reject "$d/TwoOrigins.cod" "no selected knowhow"
sed 's|using "./Base.cod" Code|type Code =: String;|' "$d/Seen.cod" >"$d/HereSeen.cod"
run_case "$d/HereSeen.cod" '17 17 41'
sed 's|using "./Base.cod" Code|type Code =: String;|' "$d/Caught.cod" >"$d/HereCaught.cod"
run_case "$d/HereCaught.cod" 41
sed 's|using "./Base.cod" Code|type Code =: String;|' "$d/BadKind.cod" >"$d/HereBad.cod"
reject "$d/HereBad.cod" "a function cannot invoke a procedure"
sed '1ctype AsciiBinCode =: String;' "$stock/Implicit.cod" >"$stock/LocalImplicit.cod"
reject "$stock/LocalImplicit.cod" "operation requires immutable"

# A client of a public helper can use its result without naming its key.
cat >"$d/Private.cod" <<'END'
default {}
type Code =: String;
using "./../knowhow/capabilities/HashOf.cod" hash_of
export func compare() -> bool {
    const ref code = "A1":Code
    return hash_of(code) == hash_of(code:String)
}
END
cat >"$d/PrivateClient.cod" <<'END'
using "./Private.cod" compare
using symbol "std:io" @print;
behave @print(if (compare()) { 41:UInt64 } else { 0:UInt64 });
END
run_case "$d/PrivateClient.cod" 41
sed '1s/ compare/ { Code, compare }/' "$d/PrivateClient.cod" >"$d/TryExpose.cod"
reject "$d/TryExpose.cod" "module selection failed (code 2)"

# A local explicit body must never be replaced by a derived one.
# The direct call runs. Constrained local overrides currently stop at
# a compiler limit until their entries can be used before publication.
sed '1ctype Code =: String;\nconst func Code.hash() -> UInt64 { return 97:UInt64 }
s/ == hash_of(code)/ == 97:UInt64/' "$d/Hash.cod" >"$d/Override.cod"
run_case "$d/Override.cod" 41
sed 's/code.hash()/hash_of(code)/' "$d/Override.cod" >"$d/OverrideBound.cod"
reject "$d/OverrideBound.cod" "could not prove the generic method"
sed 's/Code.hash/Code.other/;s/ == 97:UInt64/ == hash_of(code:String)/' "$d/OverrideBound.cod" >"$d/OtherMethod.cod"
run_case "$d/OtherMethod.cod" 41
sed '1ctype Code =: String;\nconst func Code.hash() -> UInt64 { return 97:UInt64 }' "$d/ExactStock.cod" >"$d/OverrideKey.cod"
reject "$d/OverrideKey.cod" "selected callable has no supported native import signature"
for client in Standard ExactStock; do
    {
        cat <<'END'
import "cod/operators" Eq
type Code =: String;
knowhow Eq[Code] {
    func (==)(a:const Code in L, b:const Code in R) -> bool where [const owner L, const owner R] {
        return false
    }
}
END
        tail -n +2 "$d/$client.cod"
    } >"$d/Override$client.cod"
    reject "$d/Override$client.cod" "generic call instantiation is outside"
done
sed 's/a == b && !different(a, b)/!different(a, b)/' "$d/OverrideStandard.cod" >"$d/OverrideDiff.cod"
reject "$d/OverrideDiff.cod" "generic call instantiation is outside"

# Repeat the stock caller first with the opaque key, then exactly the
# nominal declaration and selected backing from the guide.
run_case "$stock/FirstSpelling.cod" '41 41'
reject "$d/Spelling.cod" "generic call instantiation is outside"
sed -i 's/export data AsciiBinCode/export type AsciiBinCode/;s/interfaces" Hashable/interfaces" String/;/^data AsciiBinCode <: Hashable;/d' "$stock/Bin.cod"
run_case "$d/Spelling.cod" 41
# The direct method receives V from the dictionary. The relay declares
# UInt64 on the parameter itself. Both retain the table's own key laws.
sed '/audit.put/s/:UInt64//g; /post(stock,/s/:UInt64//g' "$stock/FirstSpelling.cod" >"$stock/Forward.cod"
sed 's/post(stock, /stock.put(/' "$stock/Forward.cod" >"$stock/Direct.cod"
for mode in Direct Forward; do
    run_case "$stock/$mode.cod" '41 41'
    sed '/first:Bin/s/, 1)/, -1)/' "$stock/$mode.cod" >"$stock/Negative.cod"
    reject "$stock/Negative.cod" "integer literal is outside"
    sed '/first:Bin/s/, 1)/, 1:Int64)/' "$stock/$mode.cod" >"$stock/Signed.cod"
    reject "$stock/Signed.cod" "operand checking failed (code 2)"
done
for name in FirstSpelling HashScan FailedUpdate CheckScan; do run_case "$stock/$name.cod" '41 41'; done
for name in FirstExact FirstFolded GrowthLimit; do run_case "$stock/$name.cod" '41 41 41 41'; done
run_case "$stock/CheckPair.cod" 41
sed 's/ Bin, Eq/ Bin, (==)/' "$stock/CheckPair.cod" >"$stock/Operation.cod"
run_case "$stock/Operation.cod" 2
cp "$stock/TypeOnly.cod" "$stock/ExactOperation.cod"
cat >>"$stock/ExactOperation.cod" <<'END'
using symbol "std:io" @print;
behave @print(if (same("A":Bin, "a":Bin)) { 41:UInt64 } else { 2:UInt64 });
END
run_case "$stock/ExactOperation.cod" 2
sed 's/using "cod\/operators" (==)//;s/AsciiBinCode as Bin/{ AsciiBinCode as Bin, Eq }/' "$stock/TypeOnly.cod" >"$stock/OnlyHead.cod"
reject "$stock/OnlyHead.cod" "operand checking failed (code 2)"
sed -i 's/^data AsciiBinCode =:/type AsciiBinCode =:/' "$stock/RoundTrip.cod"
run_case "$stock/RoundTrip.cod" '41 41'
sed -i 's/^data Bin =:/type Bin =:/' "$stock/Escape.cod"
reject "$stock/Escape.cod" "borrowed text result does not retain"
reject "$stock/WriteOwner.cod" "operand checking failed (code 5)"
reject "$stock/WrongNominal.cod" "operand checking failed (code 10)"
cat >"$stock/Exported.cod" <<'END'
using "./Bin.cod" { AsciiBinCode as Label, Eq }
export Label;
export Eq;
END
sed 's/Bin.cod" { AsciiBinCode/Exported.cod" { Label/' "$stock/FirstSpelling.cod" >"$stock/Catalog.cod"
run_case "$stock/Catalog.cod" '41 41'
reject "$stock/Implicit.cod" "operation requires immutable"
reject "$stock/Ambiguous.cod" "multiple selected knowhow"
sed -i 's/export data Key/export type Key/' "$stock/FaultEq.cod"
run_case "$stock/CatchEq.cod" '41 41'
sed '/using ".\/Exact.cod" Eq/d' "$stock/ExactWorld.cod" >"$stock/DerivedWorld.cod"
for name in FirstExact FirstFolded; do
    sed 's/ExactWorld/DerivedWorld/' "$stock/$name.cod" >"$stock/Worlds.cod"
    run_case "$stock/Worlds.cod" '41 41 41 41'
done
printf '%s nominal brand checks passed\n' "$checks"
