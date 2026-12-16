#!/usr/bin/env bash
# Check the installed language independently of the receiver proposal.
set -euo pipefail
ulimit -s 65536
compiler=${1:-build/bin/cod-booter}
here=$(dirname "$(realpath "$0")")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
check() {
    local file=$1
    shift
    "$compiler" --check-declarations "$file"
    "$compiler" --run "$file" > "$tmp/out"
    diff -u <(printf '%s\n' "$@") "$tmp/out"
}
check "$here/Explicit.cod" 10
check "$here/Grouping.cod" 1 2 1 2 33
for order in left right; do
    term='choose(first, choose(second, last))'
    if [[ $order == left ]]; then term='choose(choose(first, second), last)'; fi
    sed -e '/    action pair = choose/d' -e "s/choose(first, pair)/$term/" "$here/Grouping.cod" > "$tmp/Inline.cod"
    if [[ $order == left ]]; then
        check "$tmp/Inline.cod" 1 1 1 1 114
    else
        check "$tmp/Inline.cod" 1 2 1 2 33
    fi
done
# The nominal report failure is specific to checking partially applied calls.
cp "$here"/../../level-2/nominal-action-arguments/*.cod "$tmp/"
report=(1 33 171080 34 171099 1 33 171080 34 171099)
if "$compiler" --check-declarations "$tmp/__main__.cod" > "$tmp/log" 2>&1; then exit 1; fi
grep -q '48:19:.*code 186' "$tmp/log"
"$compiler" --run "$tmp/__main__.cod" > "$tmp/out"
diff -u <(printf '%s\n' "${report[@]}") "$tmp/out"
sed 's/file()/record(17:UInt64,1080:Outcome)/' "$tmp/__main__.cod" > "$tmp/One.cod"
if "$compiler" --check-declarations "$tmp/One.cod" > "$tmp/log" 2>&1; then exit 1; fi
grep -q '49:12:.*code 186' "$tmp/log"
sed 's/audited_order(1080:Outcome/checked(17:UInt64,1080:Outcome/' "$tmp/One.cod" > "$tmp/Two.cod"
check "$tmp/Two.cod" "${report[@]}"
echo 'explicit choice, grouping and nominal report controls passed'
