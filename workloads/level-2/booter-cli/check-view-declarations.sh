#!/usr/bin/env bash
set -euo pipefail

source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
booter=$(realpath -- "${1:?usage: check-view-declarations.sh /path/to/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/cod-view-declarations.XXXXXXXX")
trap 'rm -f -- "$stage/Rejected.cod"; rmdir -- "$stage"' EXIT
export TMPDIR="$stage"

check_rejected() {
    local written=$1
    local expected=$2
    local command=${3:---check-declarations}
    local output
    printf '%s\n' "$written" >"$stage/Rejected.cod"
    if output=$("$booter" "$command" "$stage/Rejected.cod" 2>&1); then
        printf 'Unexpected acceptance of %s\n' "$written" >&2
        return 1
    fi
    if [[ "$output" != *"$expected"* ]]; then
        printf 'Unexpected diagnostic for %s\n%s\n' "$written" "$output" >&2
        return 1
    fi
}

for width in 32 64; do
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/ViewDeclarations.cod"
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/ViewDeclarations.cod")
    test "$output" = 42
done

check_rejected 'view Cursor[owner O, O] { val position:UInt64 }' 'name binding failed (code 5)'
check_rejected 'view Cursor[owner O] { val position:UInt64, val position:UInt64 }' 'name binding failed (code 5)'
check_rejected 'view Cursor[owner O] { const ref source:const String in Missing }' 'name binding failed (code 4)'
check_rejected 'view Cursor[T, owner O] { const ref source:const String in T }' 'name binding failed (code 4)'
check_rejected 'view Cursor[owner O] { ref source:O in O }' 'name binding failed (code 3)'
check_rejected 'view Cursor { val source:String }' 'requires a fixed-size bits type'
check_rejected 'view Cursor { val source:String }' 'requires a fixed-size bits type' --run
check_rejected $'data Text { source:String }\nview Cursor { val source:Text }' 'requires a fixed-size bits type'
check_rejected $'view Cursor { val position:UInt64 }\nregion Scratch { ref cursor:Cursor }' 'lexical record is outside the supported compiler profile'
check_rejected $'view Cursor { val position:UInt64 }\ndata Scratch[T] { val item:T }\nregion R { ref cursor:Scratch[Scratch[Cursor]] }' 'lexical record is outside the supported compiler profile'
check_rejected 'export view Cursor { val position:UInt64 }' 'lexical record is outside the supported compiler profile'
check_rejected $'view Cursor { val position:UInt64 }\nexport Cursor;' 'lexical record is outside the supported compiler profile'
printf 'Lexical record declarations checked at both owner widths\n'
