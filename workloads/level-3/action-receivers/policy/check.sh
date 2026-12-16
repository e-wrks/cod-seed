#!/bin/bash
# Test operation evidence on receiver records independently of callable views.
set -eu
tool=${1:-build/checked/bin/cod-booter}
here=$(dirname "$0")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
cp "$here"/*.cod "$tmp/"
for source in "$here"/*.cod.in; do
    cp "$source" "$tmp/$(basename "$source" .in)"
done
pass() {
    local name=$1
    shift
    "$tool" --check-declarations "$tmp/$name.cod"
    "$tool" --run "$tmp/$name.cod" > "$tmp/out"
    diff -u <(printf '%s\n' "$@") "$tmp/out"
}
reject() {
    local name=$1 text=$2 mode rc
    for mode in --check-declarations --run; do
        rc=0
        "$tool" "$mode" "$tmp/$name.cod" > "$tmp/log" 2>&1 || rc=$?
        [[ $rc == 1 || $rc == 2 ]]
        grep -Fq "$text" "$tmp/log" || { cat "$tmp/log"; exit 1; }
    done
}
pass Test 11 41 12 0
for module in One Override Conditional Two; do
    sed "2i using \"./$module.cod\" Retry" "$tmp/Test.cod" > "$tmp/Use$module.cod"
done
pass UseOne 11 41 0
pass UseOverride 0 12 0
sed -e '1c using "./Promise.cod" grant' -e 's/retry(/grant(/g' "$tmp/UseOne.cod" > "$tmp/Bound.cod"
pass Bound 11 41 0
sed 's/, Decision }/ }/' "$tmp/Test.cod" > "$tmp/Absent.cod"
sed 's/retry(no,no)/retry(no,zero)/' "$tmp/Test.cod" > "$tmp/Mixed.cod"
for name in Absent Mixed; do reject "$name" 'no selected knowhow implementation'; done
cp "$tmp/Override.cod" "$tmp/Other.cod"
sed '2i using "./Other.cod" Retry' "$tmp/UseOverride.cod" > "$tmp/Tie.cod"
reject Tie 'multiple selected knowhow implementations'
for name in UseConditional UseTwo; do
    reject "$name" 'generic type instantiation is outside the supported compiler profile'
done
