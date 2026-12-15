#!/usr/bin/env bash
# Check a single compiler installation, with no changes to its library.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/dotted.XXXXXXXX")
trap 'rm -r -- "$stage"' EXIT
cd "$stage"
mkdir provider
cp "$here"/*.cod .
for package in bin-keys container-counts container-membership path-resolution; do
    mkdir "$package"
    cp "$here/../$package/"*.cod "$package/"
done

accept() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > result
    diff -u <(printf '%s\n' "$2" | tr ' ' '\n') result
    "$booter" --emit-c-provider "$1.cod" provider
    test -s provider/cod_providers.h && test -s provider/cod_providers.c
    rm provider/cod_providers.{h,c}
}
reject() {
    local mode rc
    for mode in --check-declarations --run --emit-c-provider; do
        local args=("$mode" "$1.cod")
        if [[ $mode == --emit-c-provider ]]; then args+=(provider); fi
        rc=0
        "$booter" "${args[@]}" > result 2> issue || rc=$?
        if [[ $rc == 0 || $rc -gt 8 ]] || ! grep -Fq "$2" issue || [[ -s result || -e provider/cod_providers.c ]]; then
            cat result issue >&2
            echo "unexpected $1 $mode ($rc)" >&2
            exit 1
        fi
    done
}

cp "$here/../container-interface-stock.cod" Imported.cod
cat container-membership/Stock.cod <(tail -n +2 Imported.cod) > Public.cod
sed 's/^export //' Public.cod > Private.cod
sed 's/^export func/func/' container-membership/Stock.cod > Hidden.cod
sed 's|container-membership/Stock|Hidden|' Imported.cod > Leak.cod
for client in Imported Public Private; do accept "$client" '37 37'; done
reject Leak 'Leak.cod:10:'
sed -i 's/const func Samples/const proc Samples/' container-counts/Samples.cod
reject container-counts/CheckSeries 'CheckSeries.cod:7:'
sed -i 's/export func samples/export proc samples/' container-counts/CountSeries.cod
accept container-counts/CheckSeries 3

accept bin-keys/CountMember '2 2'
sed 's/Decoy.cod" len/Decoy.cod" len as measure/;s/len(stock)/measure(stock)/;s/(selected).len()/selected.measure()/' \
    bin-keys/CountMember.cod > bin-keys/Measure.cod
accept bin-keys/Measure '97 97'
sed '/CountDecoy/d; /region Store/i func measure(table:const dict[K,V] in O) -> UInt64 where {K,V,const owner O} { return 96:UInt64 }
s/97:UInt64/96:UInt64/g' bin-keys/Measure.cod > bin-keys/Local.cod
accept bin-keys/Local '96 96'

accept Model 93
sed 's/Node.cod" Node/Forward.cod" Alias/' Model.cod > Alias.cod
accept Alias 93
for policy in Integer Alternative; do
    sed "1ausing \"./$policy.cod\" score" Model.cod > "Use$policy.cod"
    sed 's/n.score()/score(n)/' "Use$policy.cod" > "Bare$policy.cod"
done
accept UseInteger 93
accept UseAlternative 97
accept BareAlternative 97
reject BareInteger 'BareInteger.cod:8:'
sed 's/n.score()/score(n)/' Model.cod > Bare.cod
reject Bare 'Bare.cod:7:'
sed 's/export func score/func score/' Node.cod > Internal.cod
sed 's/Node.cod/Internal.cod/' Model.cod > PrivateHome.cod
reject PrivateHome 'PrivateHome.cod:7:'
sed 's/return 97:UInt64/return node.value.bad/' Alternative.cod > Bad.cod
sed 's/Alternative.cod/Bad.cod/' UseAlternative.cod > UseBad.cod
reject UseBad 'UseBad.cod:8:'
cat >> Node.cod <<'COD'
export const func Node[T].score(val key:UInt64) -> UInt64 where {T} { return 99:UInt64 }
COD
accept Model 93
accept UseAlternative 97
sed 's/n.score()/n.score(7:UInt64)/' UseAlternative.cod > Member.cod
accept Member 99

for name in Join CheckPolicy; do
    sed -i -E 's/(full|path)\.canonicalize\(/(\1).canonicalize(/g' "path-resolution/$name.cod"
    accept "path-resolution/$name" '41 41'
done
accept Once '41 41'
