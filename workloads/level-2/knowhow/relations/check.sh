#!/usr/bin/env bash
# Run at the repository root. Each changed rule gets a fresh module graph.
set -euo pipefail
compiler=${1:-build/bin/cod-booter}
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
cp -R workloads/level-2/{knowhow,bin-keys,nominal-brands} "$tmp/"
k=$tmp/knowhow
d=$k/relations
e=$k/equality
b=$tmp/nominal-brands
checks=0
run_case() {
    local file=$1 expected=$2 result
    "$compiler" --check-declarations "$file.cod"
    result=$("$compiler" --run "$file.cod")
    if [[ ${result//$'\n'/ } != "$expected" ]]; then
        printf '%s expected %s, received %s\n' "$file" "$expected" "$result" >&2
        exit 1
    fi
    checks=$((checks+2))
}
reject() {
    local mode result status file=$1 where=${2:-$1}
    for mode in --check-declarations --run; do
        status=0
        result=$("$compiler" "$mode" "$file.cod" 2>&1) || status=$?
        if [[ $status != 1 && $status != 2 ]] || [[ $result != *"$where.cod:"*"error:"* ]]; then
            printf '%s %s returned %d\n%s\n' "$mode" "$file" "$status" "$result" >&2
            exit 1
        fi
        checks=$((checks+1))
    done
}

run_case "$d/Map" 41
mkdir "$k/composed"
cp "$d"/{Map,Paired,Checks,Models,Vendor}.cod "$k/composed/"
cat >> "$k/composed/Paired.cod" <<'EOF'

export knowhow Inspect[T] {
    export proc inspect(a:const T in L, b:const T in R) -> bool where [const owner L, const owner R]
    export proc reject(a:const T in L, b:const T in R) -> bool where [const owner L, const owner R]
}
knowhow Within[T] reduces to Inspect[T] where [T] { one = reject, two = inspect }
EOF
sed -i 's/Within/Inspect/g;s/func one/func reject/;s/func two/func inspect/' "$k/composed"/{Checks,Map}.cod
run_case "$k/composed/Map" 41
sed -i 's/one = reject, two = inspect/one = inspect, two = reject/' "$k/composed/Paired.cod"
run_case "$k/composed/Map" 0
sed -i 's/forward = two, back = one/forward = one, back = two/' "$d/Paired.cod"
run_case "$d/Map" 0
sed -i 's/, back = two//' "$d/Paired.cod"
reject "$d/Paired"
reject "$d/Loop"
reject "$d/Covered"
sed 's/HasSerial/serial/' "$d/Scans.cod" > "$d/OperationOnly.cod"
reject "$d/OperationOnly"
run_case "$d/Same" 41
run_case "$d/Folded" 41
run_case "$k/seals/Ordered" '41 42 43'
run_case "$d/Scans" '3 7 41'
run_case "$d/Override" 0
run_case "$d/Direct" '3 7 41'
sed '1ausing "./Plant.cod" SameSeal' "$d/Direct.cod" > "$d/DirectPlant.cod"
run_case "$d/DirectPlant" 0
sed 's/accepts;$/accepts as check_scan;/;s/!accepts(/!check_scan(/' "$d/Direct.cod" > "$d/Alias.cod"
run_case "$d/Alias" '3 7 41'
sed 's/17:UInt64; plant <- 7/18:UInt64; plant <- 7/' "$d/Scans.cod" > "$d/Other.cod"
run_case "$d/Other" '3 7 0'

sed 's|./Vendor.cod" { SealMatch, accepts }|./Facade.cod" { Acceptance, check_scan }|;s/SealMatch\[/Acceptance[/;s/accepts(/check_scan(/' "$d/Inspect.cod" > "$d/FacadeRead.cod"
sed 's/Inspect.cod/FacadeRead.cod/' "$d/Scans.cod" > "$d/ScansVia.cod"
run_case "$d/ScansVia" '3 7 41'
sed 's|./Vendor.cod" accepts|./Facade.cod" check_scan|;s/accepts(/check_scan(/' "$d/Direct.cod" > "$d/Renamed.cod"
run_case "$d/Renamed" '3 7 41'
sed -e '1iusing "./Facade.cod" { Acceptance, check_scan };' \
    -e 's/!accepts(x, y)/!accepts(x, y) || !check_scan(y, x)/' "$d/Direct.cod" > "$d/BothPaths.cod"
run_case "$d/BothPaths" '3 7 7 3 41'

# The same inputs in independent controllers still supply distinct roles.
for client in Direct Scans; do
    sed 's/const ref x = make Scan/own region p:Room <- make region(32:UInt64 -> ptr_bits) {};\n    own region q:Room <- make region(64:UInt64 -> ptr_bits) {};\n    const ref x = make Scan in p/;s/y = make Scan/y = make Scan in q/; /proc test/i region Room {}' \
        "$d/$client.cod" > "$d/Regional.cod"
    run_case "$d/Regional" '3 7 41'
done

sed 's|"./Inspect.cod" matches|"./Vendor.cod" accepts|;s/matches(/accepts(/' "$d/Failure.cod" > "$d/DirectFault.cod"
for client in Failure DirectFault; do run_case "$d/$client" '3 23 41'; done
sed -i 's/scan.plant == 3/scan.plant == 7/' "$d/Faulty.cod"
for client in Failure DirectFault; do run_case "$d/$client" '3 23 7 23 41'; done

# The conditional adapter keeps its own bounds and both opposite-owner calls.
sed -i 's|"./Vocabulary.cod"|"ordering"|g' "$k"/Conditional{,Owners}.cod
sed -i '2iusing "ordering" cross_eq\nusing "./Conditional.cod" CrossComparable
/    return case/i\    if (cross_eq(shipping.parcel, warehouse.limit) != (grams == 3:UInt64)) return 0:UInt64;' "$k/ConditionalOwners.cod"
run_case "$k/ConditionalOwners" '41 42 43 41 42 43'

# The predicate is the one written in the template. An ordinary procedure
# is still a procedure when reached through that template.
run_case "$d/Decrease" '11 41'
sed 's/proc test/func test/' "$d/Decrease.cod" > "$d/Pure.cod"
reject "$d/Pure"
sed -i 's/== LT/== GT/' "$d/Flag.cod"
run_case "$d/Decrease" '11 0'
sed -i 's/ProcRate/Rate/' "$d/Pure.cod"
run_case "$d/Pure" 0
sed -i 's/    proc flag/    func flag/' "$d/Flag.cod"
reject "$d/Decrease"
run_case "$d/Pure" 0

# A fulfilled operation is in scope locally. Selecting the head in
# another module does not by itself select the bare family.
sed 's|"./Bytes.cod" { CrossEq, cross_eq }|"./Relation.cod" CrossEq|' "$b/MixedComparison.cod" > "$b/Local.cod"
run_case "$b/Local" 0
sed 's/b:const Code/b:const String/;s/"B":Code/"B"/;s/"ab":Code/"ab"/' "$b/Local.cod" > "$b/Written.cod"
run_case "$b/Written" 0
# In the bundled family, the repeated Code demand reduces to exact Eq.
# The mixed implementation still serves the written Code,String demand.
sed -e 's|"./Relation.cod" CrossEq|"ordering" CrossEq;\nusing "cod/operators" Eq;|' \
    -e 's/"B":Code/"A":Code/' "$b/Local.cod" > "$b/Reduced.cod"
run_case "$b/Reduced" 0
sed 's/b:const Code/b:const String/;s/"A":Code/"A"/;s/"ab":Code/"ab"/' "$b/Reduced.cod" > "$b/Mixed.cod"
run_case "$b/Mixed" 41
sed '/cod\/operators/d' "$b/Reduced.cod" > "$b/NoRight.cod"
reject "$b/NoRight"
{ cat "$b/Folded.cod"; tail -n +2 "$b/Direct.cod"; } > "$b/Equal.cod"
run_case "$b/Equal" 41
sed 's/(==)/Eq/' "$b/Direct.cod" > "$b/OnlyHead.cod"
reject "$b/OnlyHead"

# Each caller must supply the requirement of the selected operation.
sed -i '2iusing symbol "./../Threshold.cod" @threshold' "$e/ProcRate.cod"
sed -i 's/@print(11:UInt64)/@print(@threshold)/' "$e/ProcRate.cod"
sed -e '2iusing symbol "./../Threshold.cod" @threshold' -e '/proc test()/a\    effect @threshold <- 11:UInt64;' "$e/ProcLabels.cod" > "$e/Supplied.cod"
run_case "$e/Supplied" '11 11 11 41'
reject "$e/ProcLabels"
sed -e 's/{ Label, Comparable }/{ Label, Comparable, cmp }/' -e 's|using "./ProcDiff.cod" different|using "ordering" Ordering {..}|' \
    -e 's/if (!different(x, y).*/if (cmp(x, y) != LT) return 1:UInt64;/' "$e/Supplied.cod" > "$e/Direct.cod"
sed 's/, cmp }/ }/;s/cmp(x/compare(x/;1iusing "./../relations/Compare.cod" compare' "$e/Direct.cod" > "$e/Through.cod"
for client in Direct Through; do
    run_case "$e/$client" '11 41'
    sed '/@threshold/d' "$e/$client.cod" > "$e/Absent.cod"
    reject "$e/Absent"
done
cp "$k/Threshold.cod" "$e/Other.cod"
sed 's|./../Threshold.cod|./Other.cod|' "$e/Supplied.cod" > "$e/Unrelated.cod"
reject "$e/Unrelated"
sed -i '/behave @print/i\        effect @threshold <- 11:UInt64;' "$e/ProcRate.cod"
run_case "$e/ProcLabels" '11 11 11 41'

# Removing either edge prevents resolution. Each malformed relation
# must be rejected even in the absence of calls.
cp "$d/Vendor.cod" "$tmp/original"
sed '/^knowhow SealMatch/,/^}/d' "$tmp/original" > "$d/Vendor.cod"
reject "$d/Scans"
sed '/^knowhow SameSeal/,$d' "$tmp/original" > "$d/Vendor.cod"
reject "$d/Scans"
run_case "$d/Override" 0
for edit in 's/^knowhow SealMatch/export knowhow SealMatch/' \
    's/accepts = same_seal/unknown = same_seal/' \
    's/accepts = same_seal/accepts = unknown/' \
    's/accepts = same_seal/accepts = same_seal, accepts = same_seal/' \
    's/reduces to SameSeal\[T\]/reduces to HasSerial[T]/;s/= same_seal/= serial/' \
    's/derives from HasSerial\[T\]/derives from HasSerial[U]/' \
    's/serial(a) == serial(b)/serial(a) == serial(a)/'; do
    sed "$edit" "$tmp/original" > "$d/Vendor.cod"
    reject "$d/Vendor"
done
for edge in SealMatch SameSeal; do
    { cat "$tmp/original"; sed -n "/^knowhow $edge/,/^}/p" "$tmp/original"; } > "$d/Vendor.cod"
    reject "$d/Vendor"
done
sed '/^knowhow SameSeal/,$d' "$tmp/original" > "$d/Vendor.cod"
echo 'knowhow SameSeal[T] reduces to SameSeal[T] where [T] { same_seal = same_seal }' >> "$d/Vendor.cod"
reject "$d/Vendor"
printf 'knowhow relations passed %s checks\n' "$checks"
