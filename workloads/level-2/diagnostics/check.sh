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
    local file=$1 site=$2 text=$3 coverage=$4 mode status expected
    for mode in --check-declarations --emit-c-provider --run; do
        status=0
        expected=$coverage
        local cmd=("$booter" "$mode" "$file.cod")
        if [[ $mode == --emit-c-provider ]]; then cmd+=(provider); fi
        if [[ $mode == --run ]]; then expected=1; fi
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
check path-resolution/Join 15:30 'catch IOException or declare it' 8
check argument-defaults/Expired 16:27 'region custody is unproved at this use after consuming call entry' 8
echo 'Caller sites, declaration identities, kind, failures, custody and independent later errors matched'
