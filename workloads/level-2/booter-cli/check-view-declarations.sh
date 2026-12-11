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

view='view Cursor[owner L, T, owner R] {
    const ref left:const T in L,
    const ref right:const String in R,
    val offset:UInt64,
}'
factory='func cursor(left:const String in A, right:const String in B)'
roles='where {const owner A, const owner B}'
ordered='{ offset_value -> offset, right -> right, left -> left }'
valid_factory="$view
$factory -> Cursor[A, String, B] $roles { val offset_value <- 0:UInt64; return $ordered }"
check_rejected "$valid_factory" 'lexical record is outside the supported compiler profile'
check_rejected "$valid_factory" 'lexical record is outside the supported compiler profile' --run
check_rejected "$view
func shared(text:const String in A) -> Cursor[A, String, A] where {const owner A} {
    return { 0:UInt64 -> offset, text -> right, text -> left }
}" 'lexical record is outside the supported compiler profile'
check_rejected "$view
$factory -> Cursor[A, String] $roles { return $ordered }" 'wrong number of generic type arguments'
check_rejected "$view
$factory -> Cursor[Float64, String, B] $roles { return $ordered }" 'name binding failed (code 1)'
check_rejected "$view
$factory -> Cursor[A, A, B] $roles { return $ordered }" 'name binding failed (code 1)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right, left -> unknown }
}" 'the lexical record has no result component with this label'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right, left -> right }
}" 'this result component is supplied more than once'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right }
}" 'a lexical record result component is missing'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles { return $ordered }" 'name binding failed (code 1)'
check_rejected "$view
func inspect(source:const String in A, view it:const Cursor[A, String, A]) -> UInt64 where {const owner A} {
    return 7:UInt64
}" 'lexical record is outside the supported compiler profile'
check_rejected "$view
func inspect(source:const String in A, view it:const Cursor[Float64, String, A]) -> UInt64 where {const owner A} {
    return 7:UInt64
}" 'name binding failed (code 1)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right, left -> left }
}
proc read(left:const String in A, right:const String in B) -> void $roles {
    view it:Cursor[Float64, String, B] := cursor(left, right);
    return
}" 'name binding failed (code 1)'
check_rejected 'func inspect(view it:const UInt64) -> UInt64 { return 7:UInt64 }' 'this binding requires a lexical record type'
check_rejected 'func inspect() -> void { view it:UInt64 := 7:UInt64; return }' 'this binding requires a lexical record type'
printf 'Lexical record declarations and result labels checked\n'
