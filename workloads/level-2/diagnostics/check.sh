#!/usr/bin/env bash
# Run against one installation. Keep all source mutations private to this test.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/diagnostics.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
"$here/receivers.sh" "$booter"
"$here/../path-resolution/check-scopes.sh" "$booter"
cd "$stage"
mkdir provider
for package in bin-keys container-counts container-membership path-resolution argument-defaults ../level-1/modules; do
    mkdir "${package##*/}"
    cp "$here/../$package/"*.cod "${package##*/}/"
done

accept() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > result
    diff -u <(printf '%s\n' "$2" | tr ' ' '\n') result
    "$booter" --emit-c-provider "$1.cod" provider
    test -s provider/cod_providers.h && test -s provider/cod_providers.c
    rm provider/cod_providers.{h,c}
}
accept bin-keys/CheckQuery '41 41'
accept container-counts/CheckCounts '3 2 3 2 3 3 2 3 2 3'
accept container-membership/Visibility '1 0 1 1 0 1'
accept modules/CheckAmounts '4200 4200'
accept path-resolution/Join '41 41'
accept argument-defaults/Before '5 7 1'

sed -i 's/proc count_bins/func count_bins/' container-counts/CountMap.cod
sed -i 's/proc visible/func visible/' container-membership/Queries.cod
# The same relay functions may select concrete functions under a proc ceiling.
sed '/Snapshot.cod/d; /Inventory.cod/d; /const ref catalog/,/count_bins(catalog))$/d' \
    container-counts/CheckCounts.cod > container-counts/Concrete.cod
sed 's/has_bin/visible/g' container-membership/CheckLabels.cod > container-membership/Concrete.cod
accept container-counts/Concrete '3 3'
accept container-membership/Concrete '41 41'

sed -i 's/(18446744073709551615) }/(7:Int64) }/' modules/CheckAmounts.cod
sed -i '/catch (failure:const IOException)/,+1d' path-resolution/Join.cod
cat > bin-keys/Route.cod <<'COD'
"""Re-export the comparison key and a lookalike."""
default {}
using "./Bin.cod" AsciiBinCode as Chosen
using "./Replica.cod" AsciiBinCode as Different
export Chosen
export Different
COD
sed '1,2cusing "./Route.cod" { Chosen as Key, Different as Lookalike }
     s/:Bin, text:Other/:Key, text:Lookalike/' bin-keys/Mixed.cod > bin-keys/Renamed.cod
sed 's/:Bin, text:Other/:Other, text:Bin/' bin-keys/Mixed.cod > bin-keys/First.cod

fail() {
    cat result >&2
    echo "Unexpected diagnostic for $file ($mode, exit $status)" >&2
    exit 1
}
check() {
    local file=$1 site=$2 text=$3 coverage=$4 hosted=${5:-$4} mode status expected
    for mode in --check-declarations --emit-c-provider --run; do
        status=0
        expected=$coverage
        local cmd=("$booter" "$mode" "$file.cod")
        if [[ $mode == --emit-c-provider ]]; then cmd+=(provider); fi
        if [[ $mode == --run ]]; then expected=$hosted; fi
        "${cmd[@]}" > result 2>&1 || status=$?
        [[ $status == "$expected" && $(grep -c ': error:' result) == 1 ]] || fail
        grep -Fq "$file.cod:$site: error:" result || fail
        grep -F "$file.cod:$site:" result | grep -Eq "$text" || fail
        if ((expected == 8)); then
            grep -Fq 'diagnostic coverage incomplete' result || fail
        else
            if grep -Fq 'diagnostic coverage incomplete' result; then fail; fi
        fi
        [[ ! -e provider/cod_providers.h && ! -e provider/cod_providers.c ]] || fail
    done
    mode=--check-declarations
    local later=${file%/*}/Later.cod
    cp "$file.cod" "$later"
    printf '\nfunc later() -> UInt64 { return (2:Int64) }\n' >> "$later"
    status=0
    "$booter" "$mode" "$later" > result 2>&1 || status=$?
    if [[ $file == modules/CheckAmounts ]]; then
        [[ $status == 1 ]] || fail
    else
        [[ $status == 8 ]] && grep -Fq 'diagnostic coverage incomplete' result || fail
    fi
    [[ $(grep -c ': error:' result) == 2 ]] || fail
    grep -F "$later:$site:" result | grep -Eq "$text" || fail
    grep -Fq "$later:$(wc -l < "$later"):33: note: return expects UInt64, got Int64" result || fail
}
brands='Bin \(.*/Bin.cod::AsciiBinCode\), got Other \(.*/Replica.cod::AsciiBinCode\)'
check bin-keys/Mixed 6:30 "parameter 2 expects $brands" 8
check bin-keys/First 6:20 "parameter 1 expects $brands" 8
check bin-keys/OtherQuery 12:24 "parameter 2 expects $brands" 8
check bin-keys/WrongNominal 5:12 "return expects ${brands/Bin /Code }" 8
check bin-keys/Renamed 5:30 'parameter 2 expects Key \(.*/Bin.cod::AsciiBinCode\), got Lookalike \(.*/Replica.cod::AsciiBinCode\)' 8
check container-counts/Snapshot 8:12 'a function cannot invoke a procedure' 1
check container-membership/Visibility 10:23 'a function cannot invoke a procedure' 1
check modules/CheckAmounts 12:35 'return expects UInt64, got Int64' 1
# Completion and custody keep their existing first-rejection object path.
check path-resolution/Join 15:30 'catch IOException or declare it' 8 1
check argument-defaults/Expired 16:27 'region custody is unproved at this use after consuming call entry' 8 1
# A single rejection must not hide the next independent statement.
head -3 bin-keys/Mixed.cod > bin-keys/Four.cod
cat >> bin-keys/Four.cod <<'COD'
func mixed(text:const String in O) -> bool forall[const owner O] {
    matches(text:Bin, text:Other):void;
    matches(text:Other, text:Bin):void;
    return (2:Int64)
}
func later() -> UInt64 { return (2:Int64) }
COD
sed '5s/:Other/:Bin/' bin-keys/Four.cod > bin-keys/OneFixed.cod
sed '6s/:Other/:Bin/' bin-keys/OneFixed.cod > bin-keys/TwoFixed.cod
sed '5c\    val ok <- matches(text:Bin, text:Other);\n    if (ok) return true;' bin-keys/Four.cod > bin-keys/Dependent.cod
sed '6c\    val flag <- ok;\n    if (flag) return false;' bin-keys/Dependent.cod > bin-keys/Chain.cod
sed '6c\    {{ val ok <- true; if (ok) { matches(text:Bin, text:Other):void } }};' bin-keys/Dependent.cod > bin-keys/Shadow.cod
sed '5,6c\    {{ matches(text:Other, text:Bin):void }};\n    matches(text:Bin, text:Other):void;' bin-keys/Four.cod > bin-keys/Scope.cod
sed '5s/{{/{/;5s/}}/}/' bin-keys/Scope.cod > bin-keys/Block.cod
sed '5c\    if (false) return (2:Int64);' bin-keys/Four.cod > bin-keys/Earlier.cod
cat > bin-keys/Terminal.cod <<'COD'
func result(ok:bool) -> UInt64 {
    if (ok) { return (2:Int64) }
    else { return (3:Int64) }
}
COD

sites() {
    local file=bin-keys/$1 limit=$2 coverage=$3 mode status expected
    shift 3
    local -a cmd
    for mode in --check-declarations --emit-c-provider --run; do
        status=0
        expected=$coverage
        cmd=("$booter" "$mode" "$file.cod")
        if [[ $mode == --emit-c-provider ]]; then cmd+=(provider); fi
        if ((limit)); then cmd+=(--max-diagnostics "$limit"); fi
        "${cmd[@]}" > result 2>&1 || status=$?
        [[ $status == "$expected" && ! -e provider/cod_providers.h && ! -e provider/cod_providers.c ]] || fail
        diff -u <(printf '%s\n' "$@") <(sed -nE 's|^.*\.cod:([0-9]+:[0-9]+): error:.*|\1|p' result) || fail
        if ((expected == 8)); then
            grep -Fq 'coverage incomplete' result || fail
        elif grep -Fq 'coverage incomplete' result; then fail; fi
    done
}
sites Four 0 8 5:23 6:13 7:12 9:33
sites Four 1 8 5:23
sites Four 2 8 5:23 6:13
sites OneFixed 0 8 6:13 7:12 9:33
sites TwoFixed 0 8 7:12 9:33
sites Dependent 0 8 5:33 7:13 8:12 10:33
sites Chain 0 8 5:33 8:13 9:12 11:33
sites Shadow 0 8 5:33 6:52 7:13 8:12 10:33
sites Scope 0 8 5:16 6:23 7:12 9:33
sites Block 0 8 5:15 6:23 7:12 9:33
sites Earlier 0 8 5:23 6:13 7:12 9:33
sites Terminal 1 8 2:22
sites Terminal 2 1 2:22 3:19
for source in Four Chain Scope; do
    sed 's/:Other/:Bin/g; s/return (2:Int64)/return false/; $s/return false/return 2:UInt64/' \
        "bin-keys/$source.cod" > bin-keys/Fixed.cod
    cat >> bin-keys/Fixed.cod <<'COD'
using symbol "std:io" @print;
if (!mixed("abc")) { behave @print(later()) };
COD
    accept bin-keys/Fixed 2
done

# The return type and the assertion have their own written names.
cat > bin-keys/Aliases.cod <<'COD'
using "./Bin.cod" { AsciiBinCode as Bin, AsciiBinCode as SKU }
using "./Replica.cod" { AsciiBinCode as Other, AsciiBinCode as AlsoOther }
using "./Stock.cod" matches
func scan(text:const String in O) -> ref const SKU in O forall[const owner O] {
    return text:AlsoOther
}
COD
sed '1h;1d;2G' bin-keys/Aliases.cod > bin-keys/Swapped.cod
sed '4s/SKU/Bin/;5s/text:AlsoOther/((text:Other))/' bin-keys/Aliases.cod > bin-keys/Grouped.cod
sed '1,2cusing "./Route.cod" { Chosen as SKU, Chosen as Bin, Different as AlsoOther, Different as Other }' \
    bin-keys/Aliases.cod > bin-keys/Facade.cod
sed '4s/ref const SKU in O/bool/;5c\    return matches(text:AlsoOther -> b, text:SKU -> a)' \
    bin-keys/Aliases.cod > bin-keys/Reverse.cod
aliases='SKU \(.*/Bin.cod::AsciiBinCode\), got AlsoOther \(.*/Replica.cod::AsciiBinCode\)'
for source in Aliases Swapped; do
    check "bin-keys/$source" 5:12 "return expects $aliases" 8
    sed '5s/AlsoOther/Bin/' "bin-keys/$source.cod" > bin-keys/Fixed.cod
    cat >> bin-keys/Fixed.cod <<'COD'
using symbol "std:io" @print;
if (matches(scan("A1"), "A1":Bin)) { behave @print(41:UInt64) };
COD
    accept bin-keys/Fixed 41
done
check bin-keys/Grouped 5:12 "return expects $brands" 8
check bin-keys/Facade 4:12 "return expects $aliases" 8
# No expected alias can be inferred from the second written argument.
check bin-keys/Reverse 5:20 'parameter 2 expects /.*/Bin.cod::AsciiBinCode, got AlsoOther \(.*/Replica.cod::AsciiBinCode\)' 8
echo 'Caller sites, aliases, kind, failures, custody, independent statements and later errors matched'
