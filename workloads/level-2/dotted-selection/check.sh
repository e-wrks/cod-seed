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
for package in bin-keys container-counts container-membership path-resolution borrowed-member-result; do
    mkdir "$package"
    cp "$here/../$package/"*.cod "$package/"
done

accept() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > result
    if [[ -n $2 ]]; then
        diff -u <(printf '%s\n' "$2" | tr ' ' '\n') result
    else
        test ! -s result
    fi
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
sed -i 's/ <: series//' container-counts/Samples.cod
reject container-counts/CheckSeries 'required type series'

accept bin-keys/CountMember '2 2'
sed 's/Decoy.cod" len/Decoy.cod" len as measure/;s/len(stock)/measure(stock)/;s/(selected).len()/selected.measure()/' \
    bin-keys/CountMember.cod > bin-keys/Measure.cod
accept bin-keys/Measure '97 97'
sed '/CountDecoy/d; /region Store/i func measure(table:const dict[K,V] in O) -> UInt64 where [K,V,const owner O] { return 96:UInt64 }
s/97:UInt64/96:UInt64/g' bin-keys/Measure.cod > bin-keys/Local.cod
accept bin-keys/Local '96 96'

accept LocalScore ''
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
export const func Node[T].score(val key:UInt64) -> UInt64 where [T] { return 99:UInt64 }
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

# The same precedence for a concrete record with a readonly query.
mkdir plain
for name in Model Node Alternative Integer UseAlternative UseInteger; do
    sed -e '/const func Node/d' -e 's/Node\[T\]/Node/g; s/value:T/value:UInt64/; s/\[T, const owner O\]/[const owner O]/; s/Ticket\[UInt64\]/Ticket/' \
        -e 's/return 93:UInt64/return node.value + 56:UInt64/; s/return 97:UInt64/return node.value + 60:UInt64/' \
        "$name.cod" > "plain/$name.cod"
done
accept plain/Model 93
accept plain/UseInteger 93
accept plain/UseAlternative 97
sed 's/n.score()/score(n)/' plain/UseAlternative.cod > plain/Regional.cod
sed 's/ in pool { value/ { value/' plain/Regional.cod > plain/Lexical.cod
accept plain/Regional 97
accept plain/Lexical 97

# A readonly imported formal needs a loan even in isolation. Check it
# without a field read, then in its own module and the complete caller.
sed 's/self.adjustment + issue.offset/99:UInt64/' borrowed-member-result/Independent.cod > borrowed-member-result/Constant.cod
accept borrowed-member-result/Constant ''
accept borrowed-member-result/Independent ''
accept borrowed-member-result/__main__ '41 41 77 77'

accept Fee 19
sed 's/return rate.minimum_fee/return rate.minimum_fee()/' Fee.cod > Called.cod
reject Called 'Called.cod:8:'
sed 's/\.@minimum_fee/.minimum_fee/' Called.cod > Named.cod
accept Named 19
sed 's/\.@minimum_fee/.minimum_fee/' Fee.cod > WithoutCall.cod
reject WithoutCall 'WithoutCall.cod:8:'
sed '/^const func ShippingRate/p' Fee.cod > Duplicate.cod
reject Duplicate 'ambiguous ordinary method selection'
sed 's/base_fee/minimum_fee/g; s/return self.minimum_fee/return 33:UInt64/' Fee.cod > Clash.cod
reject Clash 'ambiguous ordinary method selection'

accept Readings '41 41'
sed '/^const func Dense/p' Readings.cod > Ambiguous.cod
reject Ambiguous 'ambiguous ordinary method selection'
sed '/^const func Dense/a func ([])(table:const Dense in O, index:UInt64) -> UInt64 where [const owner O] { return 97:UInt64 }' \
    Readings.cod > Fixed.cod
accept Fixed '41 41'
sed 's/in O, index:UInt64)/in O, index:UInt64...)/' Fixed.cod > FreePack.cod
accept FreePack '41 41'
sed '/^const func Dense/c const func Dense.([])(index:UInt64...) -> UInt64 { return 31:UInt64 }
    /    if (dense/,$d' Fixed.cod > FixedFirst.cod
cat >> FixedFirst.cod <<'COD'
    return dense[1:UInt64]
}
behave @print(check(64:UInt64));
COD
accept FixedFirst 97
sed '1iusing "containers/vector" ([])' Readings.cod > Selected.cod
accept Selected '41 41'

# The compiler passes its graph visits beside rebindable scratch arrays.
accept ReadVisit '41 41'
sed 's/ref scratch = table/const ref scratch = table/' ReadVisit.cod > FixedSlot.cod
reject FixedSlot 'FixedSlot.cod:17:'
