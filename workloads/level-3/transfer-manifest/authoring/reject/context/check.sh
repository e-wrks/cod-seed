#!/usr/bin/env bash
# Characterize the 0749907 compiler. A profile limit disappearing calls
# for rechecking the behavior of that case, not preserving the diagnostic.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../../../../.."
booter=$PWD/build/checked/bin/cod-booter
stage=$(mktemp -d "${TMPDIR:-/tmp}/manifest-context.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage

cp "$here"/../{Reject,Scoped}.cod "$stage/"
sed 's/cap <- 2:UInt64;/@bound <- 2:UInt64;/' "$stage/Scoped.cod" > "$stage/WrongAccess.cod"
patch -s -p1 --fuzz=0 -d "$stage" < "$here/across.diff"

passes() {
    "$booter" --check-declarations "$1"
    "$booter" --run "$1" > "$stage/seen"
    diff -u <(echo 41) "$stage/seen"
}

stops() {
    local source=$1 marker=$2 mode status
    for mode in --check-declarations --run; do
        if "$booter" "$mode" "$source" > "$stage/seen" 2>&1; then
            echo "Recheck $mode $source" >&2
            exit 1
        else
            status=$?
        fi
        if (( status > 2 )) || ! grep -Fq "$marker" "$stage/seen"; then
            cat "$stage/seen" >&2
            exit 1
        fi
        marker=${3:-$2}
    done
}

passes "$here/../Scoped.cod"
passes "$here/../trials/Outer.cod"
stops "$stage/WrongAccess.cod" 'WrongAccess.cod:33:5:'
stops "$here/../trials/Caller.cod" 'no installed here symbol'
stops "$stage/Scoped.cod" 'this scalar symbol supply is unproved'
stops "$here/Grouped.cod" 'Grouped.cod:4:30:'
stops "$here/Indexed.cod" 'Indexed.cod:25:16:' 'lexical record is outside'
stops "$here/../Lexical.cod" 'Lexical.cod:28:16:' 'lexical record is outside'
echo "Scoped loans, guard placement, access and current profile limits agree"
