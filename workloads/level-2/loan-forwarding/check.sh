#!/usr/bin/env bash
# Check scalar and text loans at both sides of the ordinary call boundary.
set -euo pipefail
booter=$(realpath "${1:?pass a cod-booter path}")
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../..")
visits=$here/../container-membership
text=$here/../borrowed-text-field
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
ulimit -s 65536
cd "$scratch"
clang="$repo/.deps/llvm/bin/clang"
"$clang" -c "$repo/workloads/level-3/fixity-expressions/observe_move.c" -o move.o
cat > link <<EOF
#!/bin/sh
exec "$clang" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "\$@" "$scratch/move.o"
EOF
chmod +x link
export CC="$scratch/link"
mkdir provider
check() {
    echo "checking $1"
    "$booter" --check-declarations "$1"
    "$booter" --emit-c-provider "$1" provider
    "$booter" --run "$1" > actual
    if [[ -n $2 ]]; then diff -u <(printf '%s\n' "$2") actual; else [[ ! -s actual ]]; fi
}
reject() {
    local mode status
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$1")
        if [[ $mode == --emit-c-provider ]]; then args+=(provider); fi
        status=0
        "$booter" "${args[@]}" >actual 2>err || status=$?
        if ((status == 0 || status >= 126)) || ! grep -Fq "$2" err; then
            cat actual err >&2
            echo "expected rejection at $2 with $mode" >&2
            exit 1
        fi
    done
}

cp "$here/Read.cod" .
sed 's/const ref target = make UInt64 in r { 17:UInt64 }/val target <- 17:UInt64/' Read.cod > Lexical.cod
for role in owner 'const owner'; do
    for body in relay direct; do
        for extra in '' 'region Spare {}' 'data Point { n:UInt64 }'; do
            echo "$role $body $extra"
            sed "s/forall\[owner /forall[$role /" "$here/Write.cod" > Write.cod
            if [[ $body == direct ]]; then
                sed -i '1d;s/put(value)/(value <- 41:UInt64):void/' Write.cod
            fi
            echo "$extra" >> Write.cod
            { sed 's/^export //' Write.cod; tail -n +2 Read.cod; } > Local.cod
            for source in Read Local Lexical; do check "$source.cod" $'41\n41'; done
        done
    done
done
moved='result region moved'
check "$here/Move.cod" "$moved"$'\n41\n'"$moved"$'\n41\n17\n17'
sed '/^proc trial/,$d;s/^proc update/export proc update/' "$here/Move.cod" > Update.cod
{ echo 'using "./Update.cod" update'; sed -n '1,4p;/^proc trial/,$p' "$here/Move.cod"; } > Imported.cod
check Imported.cod "$moved"$'\n41\n'"$moved"$'\n41\n17\n17'

# Direct and forwarded callbacks update the same caller slot before cleanup.
cp "$visits"/{Walk,BorrowedTrace,CatchTotal}.cod .
sed 's/walk_prices(prices)/prices.visit()/' BorrowedTrace.cod > Direct.cod
sed 's/const ref trace = make UInt64 in r { 0:UInt64 }/val trace <- 0:UInt64/' BorrowedTrace.cod > LocalTrace.cod
for entry in "$visits/ExitVisit.cod" BorrowedTrace.cod Direct.cod LocalTrace.cod; do
    check "$entry" $'12\n41\n12\n41'
done
check CatchTotal.cod $'5\n5'
sed -e 's/first(width:UInt64) -> UInt64 {/first(width:UInt64, ref fallback:UInt64 in T) -> ref UInt64 in T forall[const owner T] {/' \
    -e 's/return 9:UInt64/return fallback/' -e '/^behave/d' CatchTotal.cod > Escape.cod
sed 's/return total/return fallback/' Escape.cod > Safe.cod
check Safe.cod ''
reject Escape.cod 'Escape.cod:15:16:'

# Shared spelling in either formal order, both local and imported.
ones="$moved"$'\n1\n'"$moved"$'\n1'
check "$text/Rebind.cod" "$ones"
check "$text/__main__.cod" "$moved"$'\n41\n'"$moved"$'\n41\n77\n77'
sed -e 's/^func install(ref key:Key in O, ref replacement:const Key/func install(ref key:Key in O, ref replacement:const String/' \
    -e 's/= replacement.spelling/= replacement/;s/install(key, replacement);/install(key, replacement.spelling);/' \
    "$text/Rebind.cod" > Field.cod
check Field.cod "$ones"
cp "$text/Shared.cod" .
sed -e 's/ref key:Key in O, ref replacement:const String in O/ref replacement:const String in O, ref key:Key in O/g' \
    -e 's/install(key, replacement)/install(replacement, key)/;s/replace(key, letter)/replace(letter, key)/' Shared.cod > Reverse.cod
for input in Shared.cod Reverse.cod; do
    check "$input" "$ones"$'\n2\n2'
    sed -e '/^proc trial/,$d' -e 's/^data Key/export data Key/' -e 's/^func replace/export func replace/' "$input" > Replace.cod
    { echo 'using "./Replace.cod" { Key, replace }'; sed -n '1,3p;/^region Input/p;/^proc trial/,$p' "$input"; } > Client.cod
    check Client.cod "$ones"$'\n2\n2'
done

# Force refusal at the String allocation itself, with no intervening growth.
sed '/    const ref growth/d;/    if (growth/d;s/128:UInt64/64:UInt64/' Shared.cod > Small.cod
sed 's/install(key, replacement);/install(key, make String("b") in O);/' Small.cod > Fresh.cod
sed 's/install(key, replacement);/const ref fresh = make String("b") in O; install(key, fresh);/' Small.cod > Named.cod
check Fresh.cod $'1\n1\n2\n2'
check Named.cod $'1\n1\n2\n2'
sed 's/\[owner O\]/[const owner O]/' Small.cod > Existing.cod
check Existing.cod $'1\n1\n1\n1'
sed 's/\[owner O\]/[const owner O]/' Fresh.cod > Denied.cod
reject Denied.cod 'const owner cannot'
sed -e '/const ref letter/i\    own region other:Input <- make region(width -> ptr_bits) {};' \
    -e 's/"b") in input/"b") in other/' Shared.cod > Other.cod
reject Other.cod 'Other.cod:29:15:'
echo 'loan forwarding passed'
