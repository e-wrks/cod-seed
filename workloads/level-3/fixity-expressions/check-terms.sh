#!/usr/bin/env bash
# The shared label is the only grammar edit. Observer expectations are separate.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
stage=$(mktemp -d "${TMPDIR:-/tmp}/shared-term.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
bash "$here/../parser-backtracking/stage.sh" "$stage"
b=$stage/bin/cod-booter
src=$stage/workloads/level-3/shared
mkdir -p "$src"
ln -s "$PWD/booter" "$stage/booter"
cp "$here"/*.{cod,cost,hs} "$src/"
costs() {
    local label=$1
    "$b" --check-declarations "$src/IndexedCosts.cod"
    "$b" "$src/IndexedCosts.cod" "$stage/costs.o"
    .deps/llvm/bin/clang -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/costs.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/costs"
    (cd "$src" && "$stage/costs") > "$stage/$label.cod.out"
    ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -package parser-combinators-1.3.0 \
        -outputdir "$stage/$label" "$src/Reference.hs" -o "$stage/ref"
    local files=("$src"/tooling-{missing,started,eof}.cost)
    "$stage/ref" "${files[@]}" > "$stage/$label.strict"
    "$stage/ref" --tooling "${files[@]}" > "$stage/$label.tooling"
}
costs term
diff -u <(printf '1\n%.0s' {1..25}) "$stage/term.cod.out"
sed -i 's/return "term"/return "operand"/' "$src/NamedTerm.cod"
sed -i "s/^termLabel = .*/termLabel = 'o' NonEmpty.:| \"perand\"/" "$src/Reference.hs"
# Independent result checks still use literal bytes and their lengths.
sed -i 's/"term", 0:UInt64, 4:UInt64/"operand", 0:UInt64, 7:UInt64/;s/"term"/"operand"/g' "$src/Observations.cod"
sed -i '/^func has_term/,/^}/ {s/"term"/"operand"/g;s/4:UInt64/7:UInt64/g;}' "$src/ToolingObservations.cod"
costs operand
diff -u "$stage/term.cod.out" "$stage/operand.cod.out"
for policy in strict tooling; do
    diff -u <(sed 's/term/operand/g' "$stage/term.$policy") "$stage/operand.$policy"
done
grep -F 'Missing (Span 11 11)' "$stage/operand.tooling"
grep -F 'Missing (Span 22 22)' "$stage/operand.tooling"
grep -F 'Missing (Span 10 10)' "$stage/operand.tooling"
grep -F 'Return (Span 23 45)' "$stage/operand.tooling"
test "$(grep -c Missing "$stage/operand.tooling")" = 3
test "$(grep -c '^invalid' "$stage/operand.strict")" = 8
# Deliberately leave recovery consulting the old spelling.
sed -i 's/Label:Expectation, term_label()/Label:Expectation, "term"/' "$src/Tooling.cod"
sed -i 's/Label termLabel/Label (NonEmpty.fromList "term")/' "$src/Reference.hs"
costs stale
diff -u <(sed '16s/^1$/32/;18s/^1$/32/' "$stage/operand.cod.out") "$stage/stale.cod.out"
diff -u "$stage/operand.strict" "$stage/stale.strict"
diff -u <(grep -v Missing "$stage/operand.tooling") "$stage/stale.tooling"
echo 'Shared label and stale recovery control matched'
