#!/usr/bin/env bash
# Run from the checkout with a booter path. Each probe is a separate module
# graph so another declaration cannot trigger publication on its behalf.
set -euo pipefail
booter=$(realpath "${1:?pass a cod-booter path}")
here=$(dirname "$(realpath "$0")")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ulimit -s 65536

# Expected outputs and diagnostic sites are independent of command agreement.
check() {
    local entry=$1 expected=$2 mode status
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$entry")
        if [[ $mode == --emit-c-provider ]]; then
            rm -rf "$work/provider"
            mkdir "$work/provider"
            args+=("$work/provider")
        fi
        status=0
        "$booter" "${args[@]}" >"$work/out" 2>"$work/err" || status=$?
        if [[ $expected == reject:* ]]; then
            if (( status > 0 && status < 126 )) && grep -Fq "${expected#reject:}" "$work/err" &&
                [[ ! -s $work/out ]]; then continue; fi
        elif (( status == 0 )); then
            case $mode in
                --check-declarations) [[ ! -s $work/out ]] && continue ;;
                --emit-c-provider) [[ -s $work/provider/cod_providers.c && -s $work/provider/cod_providers.h ]] && continue ;;
                --run) if diff -u <(printf '%s\n' "$expected") "$work/out"; then continue; fi ;;
            esac
        fi
        echo "$entry $mode failed expectation $expected (status $status)" >&2
        cat "$work/out" "$work/err" >&2
        exit 1
    done
}

check "$here/CheckPredicateArguments.cod" $'1\n0\n0\n1'
check "$here/CheckPredicateExits.cod" $'12\n41\n12\n41'
check "$here/CheckByteRunSpan.cod" $'1\n1'
cp "$here/PredicatePair.cod" "$work/"
cd "$work"

# One declaration, two local spellings. A completed first use must not
# supply a successful argument check for the next occurrence.
cat >Facade.cod <<'COD'
using "./PredicatePair.cod" { pair as both, lowercase as letter }
export both
export letter
COD
cat >Reused.cod <<'COD'
using "./Facade.cod" { both, letter }
using "./PredicatePair.cod" { pair, identifier_byte }
using symbol "std:io" @print
func check() -> UInt64 {
    if (!both(letter, identifier_byte, 97:UInt8, 57:UInt8)) return 7:UInt64;
    if (pair(identifier_byte, letter, 97:UInt8, 57:UInt8)) return 8:UInt64;
    return 41:UInt64
}
behave @print(check());
COD
check Reused.cod 41
sed -i '6s/57:UInt8/true/' Reused.cod
check Reused.cod 'reject:Reused.cod:6:49: error:'

for arity in 1 2; do
    parameters=a:UInt8
    inputs=2:UInt8
    if (( arity == 2 )); then parameters+=', b:UInt8'; inputs+=', 3:UInt8'; fi
    cat >Client.cod <<COD
using "./Rule.cod" rule as accepts
using symbol "std:io" @print

func test() -> UInt64 {
    return if (accepts($inputs)) { 1:UInt64 } else { 0:UInt64 }
}
behave @print(test());
COD
    for body in 'return true' 'val same <- true; return same' 'return if (a == 2:UInt8) { true } else { true }'; do
        echo "export func rule($parameters) -> bool { $body }" >Rule.cod
        check Client.cod 1
    done
done

for signature in 'func bad(byte:UInt64)' 'proc bad(byte:UInt8)'; do
    cat >Wrong.cod <<COD
using "./PredicatePair.cod" { pair, lowercase as lower }
$signature -> bool { return true }
func test() -> bool {
    return pair(lower, bad, 97:UInt8, 97:UInt8)
}
test():void;
COD
    check Wrong.cod 'reject:Wrong.cod:4:24: error:'
done

cat >Choice.cod <<'COD'
using "./Rank.cod" rank
using "std:exceptions" IndexOutOfBoundsError
using symbol "std:io" @print

proc check() -> UInt64 {
    val result <- 41:UInt64;
    try { result <- rank(7:UInt8, 9:UInt8) }
    catch (err:const IndexOutOfBoundsError) { return result };
    return result
}
behave @print(check());
behave @print(rank(7:UInt64, 9:UInt64));
COD
cat >Rank.cod <<'COD'
using "std:text-storage" utf8_byte
export func rank(a:UInt64, b:UInt64) -> UInt64 { return 97:UInt64 }
func rank(a:UInt8, b:UInt64) -> UInt64 { return utf8_byte("x", b):UInt64 }
COD
check Choice.cod $'41\n97'
echo 'func rank(a:UInt64, b:UInt8) -> UInt64 { return 99:UInt64 }' >>Rank.cod
check Choice.cod 'reject:ambiguous ordinary method selection'
sed -i '4d;3s/utf8_byte("x", b):UInt64/true/' Rank.cod
check Choice.cod 'reject:Rank.cod:3:42: error:'

cat >Deferred.cod <<'COD'
export func exact(a:UInt8, b:UInt8) -> bool { return a == b }
export func alternate(value:T) -> bool where {T} { return value.missing() }
COD
cat >Demand.cod <<'COD'
using "./Deferred.cod" { exact, alternate }
using symbol "std:io" @print
func helper() -> UInt64 { return if (exact(1:UInt8, 1:UInt8)) { 41:UInt64 } else { 0:UInt64 } }
behave @print(helper());
COD
check Demand.cod 41
sed -i 's/exact(1:UInt8, 1:UInt8)/alternate(1:UInt8)/' Demand.cod
check Demand.cod 'reject:Demand.cod:3:38: error:'
