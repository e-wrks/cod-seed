#!/bin/bash
# Run from cod-seed with a private booter.
set -euo pipefail
n=$(realpath "$(dirname "$0")")
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
p=$stage/program
bash "$n/prepare.sh" "$1" "$p"
clang=$PWD/.deps/llvm/bin/clang
moves=$PWD/workloads/level-3/fixity-expressions/observe_move.c
inc=$PWD/booter/shared/include
cd "$p"
check() {
    bin/cod-booter --check-declarations "$1"
    bin/cod-booter --emit-c-provider "$1" .
    bin/cod-booter --run "$1" >answer
    diff -u <(printf '%s\n' "$2") answer
}
reject() {
    local args mode
    for mode in --check-declarations --emit-c-provider --run;do
        args=()
        if [[ $mode == --emit-c-provider ]];then args=(.);fi
        if bin/cod-booter "$mode" "$1" "${args[@]}" >error 2>&1;then exit 1;fi
        grep -Fq "$2" error || { cat error; exit 1; }
    done
}
check Run.cod "$(printf '%s\n' 17 31 17 31 43 17 31 43 43 17 17 17 31 17 31 43 17 31 43 43 17 17)"
cp "$n/Select.cod" Left.cod
sed 's/FirstSide/LastSide/g' Left.cod >Right.cod
cp "$n/Fresh.cod" Run.cod
check Run.cod "$(printf '%s\n' 17 17 17 43 43 17 17 17 17 43 43 17)"
bin/cod-booter Run.cod fresh.o
"$clang" -std=c11 -Wall -Wextra -Werror -O1 -I"$inc" "$n/observe.c" "$moves" -DTRACE_MOVES \
    -Wl,--wrap=mremap,--wrap=cod_lang_region_reserve,--wrap=cod_lang_region_release fresh.o lib/libcod-runtime.a -o traced
./traced 2>trace >replay
diff -u answer replay
test "$(grep -c '^G.*moves 4 picks 6$' trace)" = 2
grep '^G' trace
nm -S fresh.o |grep cod.action.entries
objdump -d fresh.o|awk '/^0.*<cod.proc/{f=$0} /call.*\*/{cnt[f]++} END{for(i in cnt) print i,cnt[i]}'|sort
for order in l,r r,l; do
    sed "s/prefer(l, plain)/prefer($order)/" Run.cod > Conflict.cod
    reject Conflict.cod 'code 2)'
done
sed 's/with Alternative\[Family\] in G where/with Family in G where/' Left.cod > Weak.cod
sed 's/Left.cod/Weak.cod/' Run.cod > Absent.cod
reject Absent.cod 'no selected knowhow'
sed -e '1iusing "./LastSide.cod" Alternative;' -e 's/assert p() == 31/assert p() == 43/' Absent.cod > Selected.cod
check Selected.cod "$(printf '%s\n' 17 17 43 43 17 17 17 17 43 43 17 17)"
cp "$n/Durable.cod" .
mkdir -p .cod/packages
reject Durable.cod 'Durable.cod:16:24:'
# Same invocation type, failing only on the hidden first receiver.
cp "$n/Failure.cod" .
sed -i '1aarray Words[UInt64]:UInt64
/const Left/s/return self.n/const ref one = make Words(1:UInt64, self.n); return one[if (self.n == 17) { 1:UInt64 } else { 0:UInt64 }]/' Base.cod
check Failure.cod "$(printf '%s\n' 90 41 43)"
"$clang" -std=c11 -Wall -Wextra -Werror -O1 "$n/table.c" -o writer
"$clang" -std=c11 -Wall -Wextra -Werror -O1 -DREADER "$n/table.c" -o reader
./writer
./reader
