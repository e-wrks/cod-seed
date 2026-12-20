#!/usr/bin/env bash
# From a regular bootstrap. Pass its build directory, then the booter to check.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../..")
build=$(realpath "${1:-$repo/build}")
booter=$(realpath "${2:-$build/bin/cod-booter}")
clang=$repo/.deps/llvm/bin/clang
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
mkdir -p workloads/level-3/ops provider
ln -s "$repo/booter" booter
"$clang" -c -DTRACE_MOVES "$here/../fixity-expressions/observe_move.c" -o move.o
reader=workloads/level-3/ops
# Only the 25 declaration clauses in this frozen input have the old spelling.
git -C "$repo" show 7da160a5b6419cfb4b3288d5c620f2781052b30f:workloads/level-3/operator-declarations/Reader.cod > "$reader/Original.cod"
sed 's/where \[\(const owner\|owner\)/∀[\1/g' "$reader/Original.cod" > "$reader/Captured.cod"
# Vary only how the row reaches the statement and the spelling of its suppliers.
{
    sed '/^proc line(/,$d' "$reader/Captured.cod"
    git -C "$repo" show 34726dbf8e810cca4fa4061b77fb146054331e06:workloads/level-3/operator-declarations/Reader.cod |
        sed -n '/^proc read_row(/,/^region Result /{ /^region Result /!p; }'
    sed -n '/^region Result /,$p' "$reader/Captured.cod"
} > "$reader/Formal.cod"
for version in Captured Formal; do
    echo "reader $version"
    input=$reader/$version.cod
    "$booter" --check-declarations "$input"
    "$booter" --emit-c-provider "$input" provider
    "$booter" "$input" reader.o
    link=("$clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections
          -Ibooter/shared -Ibooter/shared/include -I"$build/first"
          reader.o "$build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c
          "$build/lib/libcod-runtime.a")
    "${link[@]}" -o plain
    "${link[@]}" -Wl,--wrap=mremap move.o -o forced
    python3 "$here/rows.py" "$tmp/plain" "$tmp/forced" "$tmp"
done

cp "$here"/{Loan,Packed,End,Invoke}.cod .
sed '/invoke() {{/d' Loan.cod > Direct.cod
# Re-enter the same supplier. The second visit must see the new slot.
sed -e 's/" invoke;/" twice;/' \
    -e '/    invoke() {{/d' \
    -e 's/    live = b;/    const ref next = new_row(b);\n    twice() {{ behave @print(original.n); behave @print(live.n); (live = next):void; }};/' \
    Loan.cod > Shared.cod
cat > link <<LINK
#!/bin/bash
exec "$clang" -Wl,--wrap=mremap "\$@" "$tmp/move.o"
LINK
chmod +x link
export CC=$tmp/link
for f in Loan Direct Shared Packed End; do
    case $f in
        Loan) expected='41 41 47 73 47 73 41 41 47 73 47 73' ;;
        Shared) expected='41 41 41 73 47 73 41 41 41 73 47 73' ;;
        Direct) expected='47 73 47 73' ;;
        Packed) expected='42 45 44 11 42 45 44 11 42 45 44 11' ;;
        End) expected='47 71' ;;
    esac
    printf '%s\n' $expected > want
    "$booter" --check-declarations "$f.cod"
    "$booter" --emit-c-provider "$f.cod" provider
    "$booter" --run "$f.cod" > actual 2> trace || { cat trace; exit 1; }
    diff -u want actual
    if [[ $f == Loan || $f == Direct || $f == Shared ]]; then [[ $(grep -cx 'large move' trace) == 2 ]]; fi
    cp "$f.cod" __main__.cod
    "$build/bin/cod-seed" --translate __main__.cod --emit-llvm main.ll
    "$CC" -O1 -Wl,--gc-sections main.ll "$build/lib/libcod-runtime.a" -o trusted
    ./trusted > actual 2> trace
    diff -u want actual
    if [[ $f == Loan || $f == Direct || $f == Shared ]]; then [[ $(grep -cx 'large move' trace) == 2 ]]; fi
    echo "$f $expected"
done
sed 's/ref live = new/const ref live = new/' Loan.cod > Fixed.cod
sed 's/ref b:Row in N/ref b:Row in B/; /proc test/s/owner N]/owner N, owner B]/' Loan.cod > WrongOwner.cod
sed 's/ref b:Row in N/ref b:const Row in N/' Loan.cod > ReadOnly.cod
sed 's/const ref live = f.active <- 43:UInt8;/& live <- 1:UInt8;/' Packed.cod > Result.cod
sed 's/f.active <- 42:UInt8/f.active <- 256:UInt64/' Packed.cod > Wide.cod
sed 's/make Row in N/make Row/' Loan.cod > Local.cod
mkdir rejected
reject() {
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$1.cod")
        if [[ $mode == --emit-c-provider ]]; then args+=(rejected); fi
        status=0
        "$booter" "${args[@]}" >out 2>err || status=$?
        if ((status == 0 || status >= 126)) || ! grep -Fq "$1.cod:$2: error: $3" err ||
            [[ -s out || -n $(ls -A rejected) ]]; then
            cat err out >&2
            echo "expected $mode to reject $1 at $2 without publication" >&2
            exit 1
        fi
    done
}
reject Local 8:5 'operand checking failed (code 5)'
reject Fixed 14:5 'a fixed reference cannot be rebound'
reject WrongOwner 14:5 'operand checking failed (code 5)'
reject ReadOnly 14:5 'operand checking failed (code 7)'
reject Result 8:44 'operand checking failed (code 7)'
reject Wide 6:19 'operand checking failed (code 2)'
