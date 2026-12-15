#!/usr/bin/env bash
# Revisit the earlier trials under the working view rules.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../../../../.."
booter=$(realpath "${1:-build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/manifest-context.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage

cp "$here"/../{Reject,Scoped}.cod "$stage/"
sed 's/cap <- 2:UInt64;/@bound <- 2:UInt64;/' "$stage/Scoped.cod" > "$stage/WrongAccess.cod"
patch -s -p1 --fuzz=0 -d "$stage" < "$here/across.diff"

passes() {
    "$booter" --check-declarations "$1"
    "$booter" --run "$1" > "$stage/seen"
    diff -u <(echo "${2:-41}") "$stage/seen"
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
passes "$here/../trials/Caller.cod"
cp "$here/../trials/Guard.cod" "$stage/"
cp "$stage/Guard.cod" "$stage/Other.cod"
caller="$here/../trials/Caller.cod"
sed '1s/@reject/@reject as @quit/;s/effect @reject/effect @quit/' "$caller" > "$stage/Alias.cod"
sed 's/    return 41/    fail(); return 41/' "$caller" > "$stage/Resume.cod"
sed '/effect @reject/d' "$caller" > "$stage/Missing.cod"
sed '1s/Guard/Other/' "$caller" > "$stage/Foreign.cod"
passes "$stage/Alias.cod"
passes "$stage/Resume.cod" 98
stops "$stage/Missing.cod" 'Guard.cod::@reject'
stops "$stage/Foreign.cod" 'Guard.cod::@reject'
stops "$stage/Scoped.cod" 'this scalar symbol supply is unproved'
stops "$here/Grouped.cod" 'Grouped.cod:4:30:'
passes "$here/Indexed.cod" 1
passes "$here/../../entry/trials/View.cod" 1
"$booter" --check-declarations "$here/../Lexical.cod"
if "$booter" --run "$here/../Lexical.cod" > "$stage/seen" 2>&1; then
    echo 'Recheck scalar reference slots in Lexical.cod' >&2
    exit 1
fi
grep -Fq 'Lexical.cod:13:8: error: lexical record is outside' "$stage/seen"
echo "Scoped loans, guard placement, access and current profile limits agree"

# A forwarded first descriptor can still return to its original supplier.
# Entering the inline second operand would print an extra 99.
passes "$here/forward/Exit.cod"
cp "$here/forward/Pair.cod" "$stage/"
for edit in 's/f() -> void/f() -> UInt64/' 's/f()/f(n:UInt64)/'; do
    sed "$edit" "$here/forward/Relay.cod" > "$stage/Wrong.cod"
    stops "$stage/Wrong.cod" 'forwarded here argument does not match'
done
