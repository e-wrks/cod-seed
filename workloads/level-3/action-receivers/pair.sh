#!/usr/bin/env bash
# Run from cod-seed. Pass the sibling cod-effects checkout and a booter.
set -euo pipefail
ulimit -s 65536
effects=${1:-../cod-effects}
compiler=${2:-build/bin/cod-booter}
rev=51729d5e0f2561db74db322f7aa6d8dad3584bde
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
git -C "$effects" show "$rev:papers/examples/ReceiverChoice.cod" > "$tmp/Input"
check() {
    local file=$1 expected=$2 mode status
    for mode in --check-declarations --run; do
        status=0
        "$compiler" "$mode" "$file" > "$tmp/out" 2>&1 || status=$?
        case $expected in
            stop) [[ $status == 1 || $status == 2 ]] && grep -q 'code 186)' "$tmp/out" || { cat "$tmp/out"; exit 1; } ;;
            limit) [[ $status == 1 || $status == 2 ]] && grep -q 'generic call instantiation' "$tmp/out" || { cat "$tmp/out"; exit 1; } ;;
            *) if ((status)); then cat "$tmp/out"; exit 1; fi
               if [[ $mode == --run ]]; then diff -u <(printf '%s\n' 10 20 10 20 10 20 "$expected") "$tmp/out"; fi ;;
        esac
    done
}
for call in 'self.first()' 'self.second()' 'invoke_first(self)' 'parse(self)'; do
    for owner in short explicit; do
        method='const proc Pair.(())() -> bool from (@print)'
        if [[ $owner == explicit ]]; then
            method='proc (const Pair in G).(())() -> bool from (@print) where [const owner G]'
        fi
        for binding in inferred written; do
            declare='action combined'
            if [[ $binding == written ]]; then declare+=':[-> bool] from (@print) in g'; fi
            expected=10
            negate='!'
            if [[ $call == 'self.second()' ]]; then expected=20; negate=''; fi
            if [[ $owner == explicit && $binding == inferred ]]; then expected=limit; fi
            if [[ $owner == explicit && $binding == written && $call == self.* ]]; then expected=stop; fi
            if [[ $owner == short && $call != self.* ]]; then expected=stop; fi
            sed -e "/^proc forward/i proc invoke_first(pair:const Pair in G) -> bool where [const owner G] { return pair.first() }\n$method { return $call }" \
                -e "s/    assert !parse(pair)/    $declare = pair;\n    assert ${negate}combined()/" "$tmp/Input" > "$tmp/Trial.cod"
            check "$tmp/Trial.cod" "$expected"
            echo "$owner $binding $call $expected"
        done
    done
done
