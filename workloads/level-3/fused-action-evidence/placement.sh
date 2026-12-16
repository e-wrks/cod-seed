#!/bin/bash
# Keep an ordinary activation separate from a requested graph allocation.
set -euo pipefail
tool=$(realpath "${1:?private booter}")
a=workloads/level-3/generic-action-architecture/native
q=workloads/level-3/native-action-bind
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
p=$work/prefix
bash "$q/prefix.sh" "$tool" "$p"
cp "$q/native/Monad.cod" "$p/lib/cod/monad/__modu__.cod"
cp "$a"/{Base,Decide}.cod "$q/native/Identity.cod" "$p/"
{
    echo 'import "monad" Alternative'
    echo 'using "./Base.cod" Family'
    sed 's/Parsing/Family/g' "$a/Ends.cod"
} > "$p/FirstSide.cod"
{
    echo 'using symbol "std:io" @print;'
    cat "$a/Use.cod"
    echo 'behave @print(observeFirstSide());'
} > "$p/Region.cod"
cd "$p"
sed '/own region g/d;s/ in g / in here /g' Region.cod > Lexical.cod
sed '/const ref slot/,/return before()/c\    return chosen()' Lexical.cod > Owner.cod
for mode in --check-declarations --emit-c-provider --run; do
    args=()
    if [[ $mode == --emit-c-provider ]]; then args=(.); fi
    bin/cod-booter "$mode" Region.cod "${args[@]}" >result
    if [[ $mode == --run ]]; then test "$(cat result)" = 17; fi
    if bin/cod-booter "$mode" Lexical.cod "${args[@]}" >result 2>&1; then exit 1; fi
    grep -F 'generic constructor placement is outside' result
    if bin/cod-booter "$mode" Owner.cod "${args[@]}" >result 2>&1; then exit 1; fi
    grep -F 'operand checking failed (code 5)' result
done
