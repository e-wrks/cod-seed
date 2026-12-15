#!/usr/bin/env bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../../build/checked/bin/cod-booter}")
scratch=$(mktemp -d "${TMPDIR:-/tmp}/view-count.XXXXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
cp "$here"/*.cod "$scratch/"
cd "$scratch"

accept() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > actual
    diff -u <(echo "$2") actual
}

refuse() {
    local status mode
    for mode in --check-declarations --run; do
        if "$booter" "$mode" "$1.cod" > actual 2>&1; then
            echo "Unexpected success for $1 ($mode)" >&2
            exit 1
        else
            status=$?
        fi
        if ((status > 2)) || ! grep -Fq "$1.cod:" actual || ! grep -Fq "$2" actual; then
            cat actual >&2
            exit 1
        fi
    done
}

accept CheckCount 42
accept Worlds $'41\n42'
sed -e '2,3d;1a using "./Limit.cod" return_limit\nusing "./Advance.cod" advance_once;' Worlds.cod > Reversed.cod
accept Reversed $'41\n42'
accept FixedUse 42
accept Checked 42
# Fixed is available only for UInt64. Its availability cannot infer T.
sed 's/it, 2:UInt64/it, 2/' Checked.cod > Bare.cod
refuse Bare 'no selected knowhow implementation'
sed '1i default UInt64;' Bare.cod > SelectedDefault.cod
accept SelectedDefault 42
# A typed witness in either position supplies T before defaulting.
sed 's/n:T)/n:T, hint:T)/' Checker.cod > WithHint.cod
for amounts in '2, 1:UInt64' '2:UInt64, 1'; do
    sed "s/Checker/WithHint/;s/it, 2:UInt64/it, $amounts/" Checked.cod > Witness.cod
    accept Witness 42
done
sed 's@./Data.cod@./CounterImpl.cod@' Checked.cod > Foreign.cod
refuse Foreign "7:12:"
accept Inside 41
# Applied lexical record layouts are currently checked in source mode.
"$booter" --check-declarations Repeated.cod
sed 's/b:Cell\[UInt64\]/b:Cell[UInt8]/' Repeated.cod > Mixed.cod
if "$booter" --check-declarations Mixed.cod > actual 2>&1; then exit 1; fi
grep -Fq "Mixed.cod:4:12:" actual
refuse Unbound 'no selected knowhow implementation'

# Either import order must see both implementations. Use only the relay.
for line in 1 4; do
    sed -e "${line}a using \"./Other.cod\" ReadCount as Alternate" \
        -e '/assert /d' CheckCount.cod > Tied.cod
    refuse Tied 'multiple selected knowhow implementations'
done

sed 's/    proc/    func/' Head.cod > FuncHead.cod
sed 's/Head.cod/FuncHead.cod/' CounterImpl.cod > WrongKind.cod
sed 's/r:Count/r:const Count/;/r.n <-/d' CounterImpl.cod > WrongAccess.cod
sed 's/view r:Count/r:const Count in O/;s/limit:UInt64) -> UInt64 {/limit:UInt64) -> UInt64 where [const owner O] {/' CounterImpl.cod > Loan.cod
sed 's/limit:UInt64) -> UInt64 {/limit:UInt64) -> UInt64 where [owner O] {/' CounterImpl.cod > Authority.cod
refuse WrongKind 'does not satisfy the required knowhow signature'
refuse WrongAccess 'does not satisfy the required knowhow signature'
refuse Loan '5:29:'
refuse Authority 'allocation through an owner'
sed -e '1a symbol @threshold:UInt64;' -e 's/< limit/< @threshold/' CounterImpl.cod > Need.cod
refuse Need 'scalar symbol supply'
sed '/    proc read_count/a\        effect @threshold <- limit;' Need.cod > Supplied.cod
sed 's/CounterImpl/Supplied/' CheckCount.cod > Installed.cod
accept Installed 42

sed 's/view r:R/view r:const R/' Forward.cod > ConstRelay.cod
sed 's/Forward.cod/ConstRelay.cod/' CheckCount.cod > Narrowed.cod
refuse Narrowed 'generic method'
echo 'Shared slots, constrained calls, independent selectors and negative cases matched'
