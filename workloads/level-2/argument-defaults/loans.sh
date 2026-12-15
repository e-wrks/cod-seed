#!/usr/bin/env bash
# Check the same written sends against local and published formals.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
scratch=$(mktemp -d "${TMPDIR:-/tmp}/borrowed-labels.XXXXXXXX")
trap 'rm -r -- "$scratch"' EXIT
mkdir "$scratch/provider"
cp "$here"/{Loans,CheckLoans,PrepareLoans,SharedLoan,ReturnedLoans}.cod "$scratch"
cp "$here/../bin-keys"/{Stock,Bin,AsciiKeys,Replica,Mixed,CheckLabels}.cod "$scratch"
cd "$scratch"

check() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --emit-c-provider "$1.cod" provider
    test -s provider/cod_providers.h && test -s provider/cod_providers.c
    rm provider/cod_providers.{h,c}
    "$booter" --run "$1.cod" > actual
    diff -u <(printf '%s\n' "$2") actual
}
reject() {
    local flag status
    local -a args
    for flag in --check-declarations --emit-c-provider --run; do
        args=("$flag" "$1.cod")
        if [[ $flag == --emit-c-provider ]]; then args+=(provider); fi
        status=0
        "$booter" "${args[@]}" > actual 2>&1 || status=$?
        if (( status != 1 && status != 2 && status != 8 )) || [[ -e provider/cod_providers.c ]] || ! grep -Fq "$2" actual; then
            echo "Recheck $1 ($flag, status $status)" >&2
            cat actual >&2
            exit 1
        fi
    done
}

check CheckLabels $'12888\n103\n12888\n12888\n12888'
sed 's/text:Bin, text:Other/text:Other -> b, text:Bin -> a/' Mixed.cod > Reversed.cod
reject Mixed 'parameter 2 expects Bin'
reject Reversed 'Reversed.cod:6:20: note: parameter 2 expects Bin'
sed 's/y -> b, x -> a/y -> missing, x -> a/' CheckLabels.cod > Unknown.cod
reject Unknown 'no parameter with this label'
sed 's/y -> b, x -> a/y -> b, x -> b/' CheckLabels.cod > Duplicate.cod
reject Duplicate 'supplies a parameter more than once'
sed 's/y -> b, x -> a/y -> b, x/' CheckLabels.cod > Order.cod
reject Order 'after an out-of-order label'
sed 's/y -> b, x -> a/-> a, y -> b/' CheckLabels.cod > Required.cod
reject Required 'a required call argument is missing'

{
    sed 's/^export func/func/' Loans.cod
    tail -n +2 CheckLoans.cod
} > Local.cod
for client in Local CheckLoans; do
    check "$client" $'65\n41'
    for key in '"F"' 'y'; do
        sed "s/$key -> b/$key -> missing/" "$client.cod" > Unknown.cod
        reject Unknown 'no parameter with this label'
        sed "s/$key -> b/$key -> a/" "$client.cod" > Duplicate.cod
        reject Duplicate 'supplies a parameter more than once'
    done
done
check PrepareLoans $'1929\n39\n1939'
sed 's/in input { 31:UInt64 }/{ 31:UInt64 }/;s/advance(first, last)/last/' SharedLoan.cod > Miss.cod
reject Miss 'operand checking failed (code 6)'
sed 's/lend(b -> b, a -> a)/lend(b -> a, a -> b)/' ReturnedLoans.cod > WrongOwner.cod
reject WrongOwner 'operand checking failed (code 5)'

export VIEW_CLANG
VIEW_CLANG=$(realpath "$(dirname "$booter")/clang")
"$VIEW_CLANG" -c "$here/../../level-3/fixity-expressions/observe_move.c" -o move.o
cat > link <<'LINK'
#!/bin/sh
exec "$VIEW_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "$@" "$PWD/move.o"
LINK
chmod +x link
export CC=$scratch/link
check SharedLoan $'result region moved\n3141\nresult region moved\n3141\nresult region moved\n41\nresult region moved\n41'
# Move the formal that supplies the return owner behind the other loan.
# Only the positional call needs to change its argument order.
sed -e 's/lend(a:const UInt64 in L, b:const UInt64 in R)/lend(b:const UInt64 in R, a:const UInt64 in L)/' \
    -e 's/borrow(ptr a:const UInt64 in L, b:const UInt64 in R)/borrow(b:const UInt64 in R, ptr a:const UInt64 in L)/' \
    Loans.cod > Later.cod
sed 's/Loans.cod/Later.cod/;s/lend(first, last)/lend(last, first)/' ReturnedLoans.cod > LaterOwner.cod
for client in ReturnedLoans LaterOwner; do
    check "$client" $'result region moved\n41\nresult region moved\n41'
done
check "$here/ScanLoans" $'result region moved\n12\nresult region moved\n12'
echo 'Stock, local and imported loans, failures and movement matched'
