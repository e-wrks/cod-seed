#!/usr/bin/env bash
# From the repository root, check the same programs in both booter modes.
set -eu
compiler=${1:-build/bin/cod-booter}
root=workloads/level-2
checks=0
run_case() {
    local file=$root/$1.cod expected=$2 output
    "$compiler" --check-declarations "$file"
    output=$("$compiler" --run "$file")
    if [[ ${output//$'\n'/ } != "$expected" ]]; then
        printf '%s expected %s, got %s\n' "$file" "$expected" "$output" >&2
        exit 1
    fi
    checks=$((checks + 2))
}

reject() {
    local file=$root/$1.cod expected=$2 mode output status
    for mode in --check-declarations --run; do
        status=0
        output=$("$compiler" "$mode" "$file" 2>&1) || status=$?
        if [[ $status != 1 && $status != 2 ]] || [[ $output != *"$file:"*"error: $expected"* ]]; then
            printf '%s %s returned %d\n%s\n' "$file" "$mode" "$status" "$output" >&2
            exit 1
        fi
        checks=$((checks + 1))
    done
}

for name in Standard Records Labels Override; do run_case "knowhow/equality/$name" 41; done
run_case knowhow/equality/ProcLabels '11 11 11 41'
run_case bin-keys/CompareOrder '1 41 1 2 41 1 2 11 42'
run_case knowhow/RuneEffects '1 2 43 1 44 1 2 44'
run_case knowhow/seals/Ordered '41 42 43'
run_case knowhow/equality/Runes '41 42 41'
run_case knowhow/GenericRunes '41 42 43'
run_case knowhow/RunePoints/__main__ '0 30028 128640 1114111 17 128640'
for name in Preferred DerivedFault CheckPair DirectOnly; do run_case "bin-keys/$name" 41; done
for name in FirstNatural NaturalLast FirstExact FirstFolded GrowthLimit; do run_case "bin-keys/$name" '41 41 41 41'; done
for name in HashScan CheckScan ReadStock FirstSpelling Tombstones CheckQuery EmptyTables CatchEq FailedHash FailedUpdate Managers; do run_case "bin-keys/$name" '41 41'; done
run_case knowhow/capabilities/HashCollision '41 41'
run_case containers-bundled-root '1234 1234'
run_case container-membership/BorrowedTrace '12 41 12 41'
run_case container-membership/CheckSlots '41 41'
run_case container-membership/CheckTreeSlots '41 41'
run_case container-membership/CheckUpdate '12 12'
run_case container-membership/ExitVisit '12 41 12 41'

reject knowhow/equality/BadKind "could not prove the generic method"
reject knowhow/equality/OperationOnly "no selected knowhow"
for name in NoEquality ForeignEquality OperationOnly; do
    reject "bin-keys/$name" "hash collection requires"
done
for name in StandaloneBound TypeOnly; do
    reject "bin-keys/$name" "no selected knowhow"
done
for name in Ambiguous AmbiguousOrder; do
    reject "bin-keys/$name" "multiple selected knowhow"
done
reject bin-keys/ProcKey "selected callable has no supported"
printf '%s passed %d checks\n' "$compiler" "$checks"
