#!/bin/bash
set -euo pipefail
here=$PWD/workloads/level-3/fused-action-evidence
prior=workloads/level-3/native-action-bind
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
bash "$prior/prefix.sh" "${1:?private booter}" "$tmp/application"
cp "$prior/native/Monad.cod" "$tmp/application/lib/cod/monad/__modu__.cod"
cp "$here"/{Index,Alternative}.cod "$here"/group/*.cod "$tmp/application/"
cd "$tmp/application"
check() {
    bin/cod-booter --check-declarations Run.cod
    bin/cod-booter --emit-c-provider Run.cod .
    bin/cod-booter --run Run.cod > got
    diff -u <(printf '%s\n' "$@") got
    echo "checkpoint passed $*"
}
reject() {
    for mode in --check-declarations --emit-c-provider --run; do
        extra=()
        if [[ $mode == --emit-c-provider ]]; then extra=(.); fi
        if bin/cod-booter "$mode" Run.cod "${extra[@]}" >got 2>&1; then
            echo "unexpected acceptance $mode" >&2
            exit 1
        fi
        grep -F "$1" got >/dev/null || { cat got >&2; exit 1; }
    done
    echo "rejected $1"
}
check 114 33 114 0 7 0 71 41 7
cp Alternative.cod Original
sed -i 's/return checkpoint(self.left, self.right)/return checkpoint(self.right, self.left)/' Alternative.cod
cp Run.cod All
# Keep just the three-leaf case. Reversing both pair calls tries the last leaf
# first. The seven must return before entering either following leaf.
sed -i '/^trial(/d' Run.cod
echo 'trial(11,9,9,5);' >>Run.cod
sed -i '/    if (mode == 10)/i\    if (mode == 11) { assert outer.visits == 1 && answer == 7; return answer };' Leaves.cod
check 7
cp Original Alternative.cod
cp All Run.cod
cp Leaves.cod Good
sed -i '/^export proc checkpoint/,/^}/s/-> UInt64 where/-> bool where/;/^export proc checkpoint/,/^}/s/return answer$/return answer == 0/' Leaves.cod
reject 'code 2)'
cp Good Leaves.cod
sed -i '1i val symbol @extra:UInt64;' Leaves.cod
sed -i '/    defer { cleaned() }/a\    assert @extra == 0;' Leaves.cod
reject 'code 2)'

# Keep the implementation unchanged. Only the concrete invocation shape,
# adapter and observations change. Both successful false values stop.
patch -s --batch --fuzz=0 -o Leaves.cod "$here/group/Leaves.cod" < "$here/group/false.diff"
sed -i '/^trial(/d' Run.cod
printf 'trial(6,6,5,9);\ntrial(4,2,4,9);\n' >> Run.cod
cmp "$here/Alternative.cod" Alternative.cod
check 0 0
