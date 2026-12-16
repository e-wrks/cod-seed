#!/usr/bin/env bash
# From the repository root after ./build.sh selfcheck.
set -euo pipefail
build=${BUILD:-build}
if (( $# == 0 )); then set -- "$build/bin/cod-booter" "$build/checked/bin/cod-booter"; fi
booters=("$@")
suite=workloads/level-2/keyed-factory
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp"/{provider,bin-keys}
cp workloads/level-2/bin-keys/{AsciiKeys,Bin,Exact,FaultEq,FaultEqual,FaultKeys,ProcNatural}.cod "$tmp/bin-keys/"
cp -r "$suite" "$tmp/"
trial=$tmp/keyed-factory
src=$trial/Test.cod
positive=0
negative=0

accept() {
    local compiler output
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$1"
        "$compiler" --emit-c-provider "$1" "$tmp/provider"
        output=$("$compiler" --run "$1")
        if [[ ${output//$'\n'/ } != "$2" ]]; then
            echo "$compiler $1 expected $2, got $output" >&2
            exit 1
        fi
    done
    positive=$((positive + 1))
}

reject() {
    local compiler mode status
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider --run; do
            args=("$mode" "$1")
            if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/provider"); fi
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if (( status == 0 || status > 2 )) || ! grep -Eq "$2" "$tmp/log"; then
                echo "$compiler $mode $1 expected rejection matching $2, got $status" >&2
                cat "$tmp/log" "$1" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

# The constant result cannot excuse a missing or differently typed root.
accept "$trial/Check.cod" 41
sed -e 's/ref reuser:Reuse/reuser:UInt64/' -e 's/reuser = make SizeClassReuse.*/reuser <- 0:UInt64/' \
    "$suite/Check.cod" > "$trial/Bad.cod"
sed 's/reuser/selected/g' "$suite/Check.cod" > "$trial/Name.cod"
sed 's/reuser/marker/g' "$trial/Bad.cod" > "$trial/Marker.cod"
for name in Bad Marker Name; do reject "$trial/$name.cod" 'structural owner'; done
for name in Check Bad; do
    sed -e '/^using ".\/Inspect.cod"/r '"$trial/Inspect.cod" -e '/^using ".\/Inspect.cod"/d' "$trial/$name.cod" > "$src"
    if [[ $name == Check ]]; then accept "$src" 41; else reject "$src" 'structural owner'; fi
done
sed 's/O:KeyedStore/O/' "$suite/Inspect.cod" > "$trial/Inspect.cod"
for name in Check Bad Marker Name; do accept "$trial/$name.cod" 41; done

# Match a renamed factory with just the branded key in scope. Vary which
# client is bound first and execute both orders. Forward selects a third Eq.
accept "$trial/First.cod" '41 41 41 41'
sed -e 's/Exact/Swap/g;s/Folded/Exact/g;s/Swap/Folded/g' \
    -e 's/exact/swap/g;s/folded/exact/g;s/swap/folded/g' "$suite/First.cod" > "$src"
accept "$src" '41 41 41 41'
accept "$trial/Fault.cod" 41
# Construction must select the key operations without invoking either.
sed -e 's|Bin.cod" AsciiBinCode as Bin|FaultKeys.cod" { AsciiBinCode as Bin, Eq }|' \
    -e '/FaultEqual.cod/d' -e '/if (!keys.add/d' -e 's/if (keys.contains("a1":Bin))/if (keys.add(key:Bin))/' \
    -e 's/{ return 41:UInt64 }/{ return if (keys.len() == 0:UInt64) { 41:UInt64 } else { 3:UInt64 } }/' \
    "$suite/Fault.cod" > "$src"
accept "$src" 41
accept "$trial/Sample.cod" '1 71 2 51 3 41'
accept "$trial/Use.cod" 41
sed 's/owner O:KeyedStore, Eq\[K\]/Eq[K], owner O:KeyedStore/' "$suite/Make.cod" > "$trial/Make.cod"
accept "$trial/Use.cod" 41
accept "$trial/First.cod" '41 41 41 41'

# An unproved body, shape or allocation permission cannot be elided.
for change in 's/return make/assert false; return make/' 's/O:KeyedStore/O/' 's/owner O/const owner O/' \
    's/, Eq\[K\]//' 's/K <: Hashable/K/'; do
    sed "$change" "$suite/Make.cod" > "$trial/Make.cod"
    reject "$trial/Use.cod" 'generic call instantiation'
done
cp "$suite/Make.cod" "$trial/"
sed 's/ref reuser:Reuse/ref reuser:const Reuse/' "$suite/Use.cod" > "$src"
reject "$src" 'structural owner'
sed 's/labels(key)/labels("A1")/' "$suite/Use.cod" > "$src"
reject "$src" 'allocation access'
sed 's/const ref keys =/const ref keys:const hash_set[String] in bins =/' "$suite/Use.cod" > "$src"
reject "$src" 'operand checking failed \(code 7\)'
# A second application in a shorter-lived owner keeps its own result.
sed 's/in other = labels(next)/in bins = labels(next)/' "$suite/Use.cod" > "$src"
reject "$src" 'operand checking failed \(code 6\)'

sed -e '/^region Stock/i\region Other { marker:UInt64 }' -e 's/other:Stock/other:Other/' \
    -e 's/^            reuser = make.*/            marker <- 0:UInt64/' "$suite/Use.cod" > "$src"
reject "$src" 'structural owner'

# Each negative keeps the same factory, only its key evidence changes.
sed '/FaultEqual.cod/d' "$suite/Fault.cod" > "$src"
reject "$src" 'no selected knowhow implementation'
sed '/FaultEqual.cod/a using "./../bin-keys/Exact.cod" Eq;' "$suite/Fault.cod" > "$src"
reject "$src" 'multiple selected knowhow implementations'
sed 's/FaultEqual.cod" Eq/ProcNatural.cod" Comparable/' "$suite/Fault.cod" > "$src"
reject "$src" 'selected callable'
sed -e 's/Bin.cod" AsciiBinCode as Bin/FaultEq.cod" { Key as Bin, Eq }/' -e '/FaultEqual.cod/d' "$suite/Fault.cod" > "$src"
reject "$src" 'nominal bound'

# Direct, explicitly adapted and aggregate entry points stay independent.
sed -e '/Make.cod/d' -e 's/labels(key)/make hash_set[String]() in bins/;s/labels(next)/make hash_set[String]() in other/' "$suite/Use.cod" > "$src"
accept "$src" 41
sed -e 's/{ String, hash_set }/{ String, hash_set, KeyedStore }/' \
    -e 's/ref reuser:Reuse/marker:UInt64/' -e 's/reuser = make SizeClassReuse.*/marker <- 0:UInt64/' \
    -e '/    {{/,/^    }};/d' -e '/    const ref keys =/i\    const ref earlier = make hash_set[String]() in (bins:KeyedStore { noreuse as reuser });' \
    "$suite/Use.cod" > "$src"
reject "$src" 'structural owner'
sed 's/labels(key)/earlier/' "$src" > "$trial/Adapted.cod"
accept "$trial/Adapted.cod" 41
sed -e 's|Make.cod" labels|Inspect.cod" inspect|' -e 's/const ref keys = labels(key);/if (inspect(key) != 41:UInt64) return 3; const ref keys = earlier;/' \
    "$src" > "$trial/InspectAfter.cod"
accept "$trial/InspectAfter.cod" 41
cp "$suite/Inspect.cod" "$trial/"
reject "$trial/InspectAfter.cod" 'structural owner'
accept workloads/level-2/bin-keys/Managers.cod '41 41'
accept workloads/level-2/containers-bundled-root.cod '1234 1234'
echo "$positive positive and $negative negative factory cases in three modes on ${#booters[@]} compiler(s)"
