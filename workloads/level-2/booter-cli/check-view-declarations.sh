#!/usr/bin/env bash
set -euo pipefail

source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
booter=$(realpath -- "${1:?usage: check-view-declarations.sh /path/to/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/cod-view-declarations.XXXXXXXX")
trap 'rm -f -- "$stage"/{Traits,Traversal,Text,Other,WrongHead,WrongElement,Warmed,Accepted,Rejected,Cursors,CursorFacade,MemberSource,FirstText,SecondText,RankFacade,ConflictingText}.cod;
      if [[ -d "$stage/worlds" ]]; then
          rm -f -- "$stage/worlds"/{Accepted,Rejected,CursorPairs,OffsetUtf8,First,Second,Missing,read,Traits,Text,Start,Unselected}.cod
          rmdir -- "$stage/worlds"
      fi
      rmdir -- "$stage"' EXIT
export TMPDIR="$stage"

check_accepted() {
    local written=$1
    local width
    printf '%s\n' "$written" >"$stage/Accepted.cod"
    for width in 32 64; do
        "$booter" --ptr-bits "$width" --check-declarations "$stage/Accepted.cod"
    done
}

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
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/ViewFormals.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/NamedStringIterator.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/AllowedByteIterator.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/AllowedRuneIterator.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/MovingTextRunes.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/__main__.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/MovingAlias.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/CursorPairClient.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/StringTypeView.cod"
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/Utf8Client.cod"
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/Utf8Client.cod" -- 'a界🚀')
    test "$output" = 41
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/MovingUtf8.cod")
    test "$output" = $'41\n41'
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/TraversalClient.cod"
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/TraversalClient.cod" -- 'a界')
    test "$output" = $'41\n0\n3\n1\n2\n1000000\n1000000'
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/ComparisonClient.cod"
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/ComparisonClient.cod")
    test "$output" = $'41\n41'
    "$booter" --ptr-bits "$width" --check-declarations "$source_dir/public-cursor/TextPairClient.cod"
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/TextPairClient.cod" -- a)
    test "$output" = $'41\n41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/ViewDeclarations.cod")
    test "$output" = 42
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/HostedNamedText.cod")
    test "$output" = 41
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/MovingNamedCursor.cod")
    test "$output" = $'41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/AllowedByteIterator.cod")
    test "$output" = $'41\n41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/AllowedRuneIterator.cod")
    test "$output" = $'41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/MovingTextRunes.cod")
    test "$output" = $'41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/__main__.cod")
    test "$output" = 41
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/MovingAlias.cod")
    test "$output" = $'41\n41'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/CursorPairClient.cod")
    test "$output" = $'41\n41\n42\n42'
    output=$("$booter" --ptr-bits "$width" --run "$source_dir/public-cursor/StringTypeView.cod" -- a界)
    test "$output" = 41
done

check_rejected 'func item() -> Rune { return "":Rune }' 'a Rune literal requires exactly one Unicode scalar'
check_rejected 'func item() -> Rune { return "ab":Rune }' 'a Rune literal requires exactly one Unicode scalar'
check_rejected 'func item() -> Rune { return "e\u{301}":Rune }' 'a Rune literal requires exactly one Unicode scalar'
check_rejected 'func item() -> Rune { return 97:Rune }' 'a Rune literal requires exactly one Unicode scalar'
check_rejected 'func equal() -> bool { return ("1":Rune) == 49:UInt32 }' 'operand checking failed (code 2)'
check_rejected 'func item() -> Rune { return ("1":Rune) + ("2":Rune) }' 'operand checking failed (code 2)'
check_rejected 'using "string" String;
func read(text:const String in O) -> bool where [const owner O] {
    view cursor := iter(text);
    return cursor.has_current()
}' 'name binding failed (code 1)'
check_rejected 'using "string" repr;
func read(text:const String in O) -> bool where [const owner O] {
    view cursor := text.iter();
    return cursor.has_current()
}' 'operand checking failed (code 11)'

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
check_accepted 'export view Cursor { val position:UInt64 }'
check_accepted $'view Cursor { val position:UInt64 }\nexport Cursor;'

# Publishing the view alone must complete the field's array member.
rune_cursor='export view Cursor[owner O] {
    const ref items:const array[Rune] in O,
    val index:UInt64,
}'
check_accepted "$rune_cursor"
check_accepted "${rune_cursor/array\[Rune\]/array[Rune, UInt32]}"
check_rejected "${rune_cursor/Rune/UInt32}" '2:5: error: lexical record is outside'
check_rejected "${rune_cursor/array\[Rune\]/array[Rune, UInt64]}" '2:5: error: lexical record is outside'
for other in 'Named' 'array[Rune, Axis]' 'array[UInt32]'; do
    check_rejected "array Named[UInt32]:Rune;
type Axis =: UInt32;
$rune_cursor
func cursor(items:const $other in O) -> Cursor[O] where [const owner O] {
    return { items -> items, 0:UInt64 -> index }
}" 'operand checking failed (code 2)'
done

cat >"$stage/Cursors.cod" <<'EOF'
export array Runes[UInt64]:Rune
export view Cursor[owner O] {
    const ref items:const Runes in O,
    val index:UInt64,
}
export view Coordinate { val offset:UInt64 }
view PrivateCursor { val index:UInt64 }
EOF
cat >"$stage/CursorFacade.cod" <<'EOF'
export from "./Cursors.cod" Cursor as PublicCursor;
EOF
check_accepted $'using "./CursorFacade.cod" PublicCursor as Cursor;\nusing "./Cursors.cod" Runes;'
check_rejected 'using "./Cursors.cod" PrivateCursor;' 'module selection failed (code 2)'
check_rejected $'using "./Cursors.cod" Coordinate;\nregion Scratch { ref cursor:Coordinate }' 'name binding failed (code 17)'
check_rejected 'export view Broken { val source:String }' 'requires a fixed-size bits type'

cp "$source_dir"/public-cursor/{Traits,Traversal,Text}.cod "$stage/"
cp "$stage/Traits.cod" "$stage/Other.cod"
sed 's/Traits.cod/Other.cod/' "$stage/Text.cod" >"$stage/WrongHead.cod"
cat >"$stage/Warmed.cod" <<'COD'
using "./Traversal.cod" admit
using "./Text.cod" String
export func warmed() -> UInt64 { return admit("a界") }
COD
sed 's/Collection\[Rune\]/Collection[UInt32]/' "$stage/Text.cod" >"$stage/WrongElement.cod"
for mode in --check-declarations --run; do
    for selection in '"string" String' '"./WrongElement.cod" String' '"./WrongHead.cod" String'; do
        check_rejected "using \"./Warmed.cod\" warmed;
using $selection;
using \"./Traversal.cod\" admit;
func run() -> UInt64 { return admit(\"a界\") }" 'required type Iterable[Rune]' "$mode"
    done
    check_rejected 'using "./Text.cod" String;
using "./Traversal.cod" prefix_size;
func run() -> UInt64 { return prefix_size("a界") }' "could not prove the generic method's field operations" "$mode"
done

cp "$source_dir/public-cursor/Allowed.cod" "$stage/MemberSource.cod"
check_rejected 'using "./MemberSource.cod" current;' 'module selection failed (code 2)'
private_member='using "./MemberSource.cod" AllowedRunes;
region Input {}
proc inspect() -> UInt64 {
    own region input:Input <- make region {};
    const ref allowed = make AllowedRunes(1:UInt64, "a":Rune) in input;
    view cursor := allowed.iter();
    return cursor.position()
}'
check_rejected "$private_member" 'operand checking failed (code 11)'
check_rejected "$private_member" 'operand checking failed (code 11)' --run

view='view Cursor[owner L, T, owner R] {
    const ref left:const T in L,
    const ref right:const String in R,
    val offset:UInt64,
}'
factory='func cursor(left:const String in A, right:const String in B)'
roles='where [const owner A, const owner B]'
ordered='{ offset_value -> offset, right -> right, left -> left }'
valid_factory="$view
$factory -> Cursor[A, String, B] $roles { val offset_value <- 0:UInt64; return $ordered }"
check_accepted "$valid_factory"
check_rejected "$valid_factory" 'lexical record is outside the supported compiler profile' --run
check_accepted "$view
func shared(text:const String in A) -> Cursor[A, String, A] where [const owner A] {
    return { 0:UInt64 -> offset, text -> right, text -> left }
}"
check_accepted "$view
func cursor(left:const CString in A, right:const String in B) -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right, left -> left }
}"
nullable_view='view Cursor[owner O] { const ptr source:const UInt64 in O }'
check_accepted "$nullable_view
func cursor(source:const UInt64 in O) -> Cursor[O] where [const owner O] {
    return { null in O -> source }
}"
check_rejected "$nullable_view
func cursor(left:const UInt64 in A, right:const UInt64 in B) -> Cursor[A] $roles {
    return { null in B -> source }
}" 'operand checking failed (code 5)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, left -> right, right -> left }
}" 'operand checking failed (code 5)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles { val offset_value <- false; return $ordered }" 'operand checking failed (code 2)'
check_rejected "$view
$factory -> Cursor[A, UInt64, B] $roles {
    return { 0:UInt64 -> offset, right -> right, left -> left }
}" 'operand checking failed (code 2)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles {
    return { 0:UInt64 -> offset, right -> right, null in A -> left }
}" 'operand checking failed (code 2)'
writable_view='view Cursor[owner O] { ref source:UInt64 in O }'
check_accepted "$writable_view
func cursor(ref value:UInt64 in O) -> Cursor[O] where [owner O] {
    return { value -> source }
}"
check_rejected "$writable_view
func cursor(value:const UInt64 in O) -> Cursor[O] where [const owner O] {
    return { value -> source }
}" 'operand checking failed (code 7)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles { return 0:UInt64 }" 'operand checking failed (code 10)'
check_rejected "$view
$factory -> Cursor[A, String, B] $roles { val offset_value <- 0:UInt64 }" 'operand checking failed (code 10)'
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
check_accepted "$view
func left(view it:const Cursor[A, String, B]) -> ref const String in A $roles {
    return it.left
}
func right(view it:const Cursor[A, String, B]) -> ref const String in B $roles {
    return it.right
}
func shared(view it:const Cursor[A, String, A]) -> ref const String in A where [const owner A] {
    return it.right
}"
check_rejected "$view
func left(view it:const Cursor[A, String, B]) -> ref const String in A $roles {
    return it.right
}" 'borrowed text result does not retain its declared owner'
check_rejected "$view
func inspect(source:const String in A, view it:const Cursor[A, String, A]) -> UInt64 where [const owner A] {
    return 7:UInt64
}" 'lexical record is outside the supported compiler profile' --run
check_rejected "$view
proc advance(view it:const Cursor[A, String, B]) -> void $roles {
    it.offset <- it.offset + 1:UInt64;
    return
}" 'operand checking failed (code 7)'
check_rejected "$view
func byte(view it:const Cursor[A, String, B]) -> UInt64 $roles {
    return it.missing
}" 'no such field in the product'
check_rejected "$view
func offset(view it:Cursor[A, String, B]) -> ref const UInt64 in A $roles {
    return it.offset
}" 'operand checking failed (code 5)'
check_rejected 'view Counter { const val offset:UInt64 }
proc advance(view it:Counter) -> void {
    it.offset <- 1:UInt64;
    return
}' 'operand checking failed (code 7)'
mutable_target='view Slot[owner O] { const ref cell:UInt64 in O }'
check_accepted "$mutable_target
proc store(view it:Slot[O]) -> void where [const owner O] {
    it.cell <- 7:UInt64;
    return
}"
check_rejected "$mutable_target
proc store(view it:const Slot[O]) -> void where [const owner O] {
    it.cell <- 7:UInt64;
    return
}" 'operand checking failed (code 7)'
check_accepted "$mutable_target
proc allocate(view it:Slot[O]) -> void where [owner O] {
    return
}"
check_rejected "$mutable_target
proc allocate(view it:const Slot[O]) -> void where [owner O] {
    return
}" 'allocation through an owner requires a writable-target input or declared result under that owner'
check_rejected "$mutable_target
proc inspect(view it:const Slot[O]) -> void where [const owner O, const owner Other] {
    return
}" 'an owner requires an input that selects it'
typed_cell='view Cell[T] { val stored:T }'
check_accepted "$typed_cell
func read(view cell:const Cell[UInt8]) -> UInt8 { return cell.stored }"
check_rejected "$typed_cell
func inspect(view cell:const Cell[String]) -> UInt64 { return 7:UInt64 }" 'requires a fixed-size bits type'
check_rejected "$view
func inspect(source:const String in A, view it:const Cursor[Float64, String, A]) -> UInt64 where [const owner A] {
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
named_text_member='using "std:text-storage" utf8_size;
func (const String in O).count_bytes() -> UInt64 where [const owner O] {
    return utf8_size(self)
}'
check_accepted "$named_text_member"
check_rejected 'export func (const String in O).count_bytes() -> UInt64 where [const owner O] { return 0:UInt64 }' \
    'public String method requires a published String type view' --run
check_rejected "$named_text_member
func use_bare(text:const String in T) -> UInt64 where [const owner T] {
    return count_bytes(text)
}" 'name binding failed (code 1)'
check_rejected 'using "std:text-storage" utf8_size;
func (const String in O).count_bytes() -> UInt64 where [owner O] {
    return utf8_size(self)
}' 'allocation through an owner requires a writable-target input or declared result under that owner'
check_accepted 'data Marker { value:UInt64 }
func (const String in O).read_marker(marker:Marker in O) -> UInt64 where [owner O] {
    return marker.value
}'
check_rejected 'using "std:text-storage" utf8_size;
func (const String in O).count_bytes() -> UInt64 where [const owner O] {
    self = "replacement";
    return utf8_size(self)
}' 'operand checking failed (code 7)'
check_rejected 'view Cursor[owner O] { const ref source:const String in O }
func (const String in O).iter(text:const String in T) -> Cursor[T] where [const owner O, const owner T] {
    return { self -> source }
}' 'operand checking failed (code 5)'

iterator='view Cursor[owner O] { const ref source:const String in O }
func (const String in O).iter() -> Cursor[O] where [const owner O] {
    return { self -> source }
}'
check_rejected "$iterator
proc use(left:const CString in L, right:const String in R) -> void where [const owner L, const owner R] {
    view selected:Cursor[R] := left.iter();
    return
}" 'operand checking failed (code 5)'
check_rejected "$iterator
func use(left:const CString in L, right:const String in R) -> ref const String in R
    where [const owner L, const owner R] {
    view selected := left.iter();
    return selected.source
}" 'borrowed text result does not retain its declared owner'

view_and_text="$iterator
func read(view it:const Cursor[O], expected:const String in O) -> ref const String in O
    where [const owner O] { return it.source }"
check_accepted "$view_and_text
func use(left:const String in L) -> ref const String in L where [const owner L] {
    view selected := left.iter();
    return read(selected, left)
}"
check_rejected "$view_and_text
func use(left:const String in L, right:const String in R) -> ref const String in L
    where [const owner L, const owner R] {
    view selected := left.iter();
    return read(selected, right)
}" 'operand checking failed (code 5)'
check_rejected "$iterator
func read(expected:const String in O, view it:const Cursor[O]) -> ref const String in O
    where [const owner O] { return it.source }
func use(left:const String in L, right:const String in R) -> ref const String in L
    where [const owner L, const owner R] {
    view selected := left.iter();
    return read(right, selected)
}" 'operand checking failed (code 5)'

check_rejected "$iterator
proc advance(view it:Cursor[O]) -> void where [const owner O] { return }
proc read(view it:const Cursor[O]) -> void where [const owner O] {
    advance(it);
    return
}" 'operand checking failed (code 7)' --run
check_rejected "$iterator
proc allocate(view it:Cursor[O]) -> void where [owner O] { return }" \
    'allocation through an owner requires a writable-target input or declared result under that owner' --run

check_rejected 'view Cursor { val offset:UInt64 }
func Cursor.advance() -> void { self.offset <- self.offset + 1:UInt64; return }
func advance(view it:const Cursor) -> void { return }
func use(view it:const Cursor) -> void { it.advance() }' 'operand checking failed (code 7)' --run
check_rejected "$iterator
func Cursor[O].advance() -> void where [owner O] { self.offset <- self.offset + 1:UInt64; return }" \
    'allocation through an owner requires a writable-target input or declared result under that owner' --run

array_iterator='array AllowedBytes[UInt64]:UInt8;
view Cursor[owner O] { const ref items:const AllowedBytes in O, val index:UInt64 }
func (const AllowedBytes in O).iter() -> Cursor[O] where [const owner O] {
    return { self -> items, 0:UInt64 -> index }
}'
check_rejected "$array_iterator
array OtherBytes[UInt64]:UInt8;
proc use() -> void {
    const ref items = make OtherBytes(2:UInt64, 17:UInt8);
    view iter := items.iter();
    return
}" 'operand checking failed (code 11)' --run
check_rejected "$array_iterator
region Input {}
proc use() -> void {
    own region input:Input <- make region() {};
    const ref items = make AllowedBytes(2:UInt64, raw) in input;
    view iter := items.iter();
    return
}" 'operand checking failed (code 196)' --run

cursor_result='using "std:text-storage" utf8_size;
using symbol "std:io" @print;
view Cursor[owner O] { const ref source:const String in O, val offset:UInt64 }'
open_cursor='func open(text:const String in O) -> UInt64 where [const owner O] {
    view cursor := text.iter();
    return cursor.offset
}
behave @print(open(""));
behave @print(42:UInt64);'
check_rejected "$cursor_result
func (const String in O).iter() -> Cursor[O] where [const owner O] {
    return { self -> source, 1:UInt64 / utf8_size(self) -> offset }
}
$open_cursor" 'division by zero' --run
check_rejected "$cursor_result
func (const String in O).iter() -> Cursor[O] where [const owner O] {
    defer { (1:UInt64 / utf8_size(self)):void; };
    return { self -> source, 0:UInt64 -> offset }
}
$open_cursor" 'division by zero' --run

c_string_member='func (const CString in O).count_bytes() -> bool where [const owner O] { return true }'
free_text_family='func count_bytes(text:const String in O) -> bool where [const owner O] { return false }'
check_accepted "$named_text_member
$c_string_member
func use(text:const CString in O) -> bool where [const owner O] { return text.count_bytes() }"
check_accepted "$c_string_member
$free_text_family
func use(text:const String in O) -> bool where [const owner O] { return text.count_bytes() }"
check_rejected "$named_text_member
func (const String in O).count_bytes() -> UInt64 where [const owner O] { return 7:UInt64 }
$free_text_family
func use(text:const String in O) -> bool where [const owner O] { return text.count_bytes() }" \
    'ambiguous ordinary method selection'
cat >"$stage/FirstText.cod" <<'COD'
export String;
export func (const String in O).rank() -> UInt64 where [const owner O] { return 41:UInt64 }
COD
cat >"$stage/SecondText.cod" <<'COD'
export String;
export func (const String in O).weight() -> UInt64 where [const owner O] { return 7:UInt64 }
COD
cat >"$stage/RankFacade.cod" <<'COD'
using "./FirstText.cod" String as Ranked;
export Ranked;
COD
cat >"$stage/ConflictingText.cod" <<'COD'
export String;
export func (const String in O).rank() -> UInt64 where [const owner O] { return 9:UInt64 }
COD
cat >"$stage/Accepted.cod" <<'COD'
using "./FirstText.cod" String as First;
using "./SecondText.cod" String as Second;
using "./RankFacade.cod" Ranked;
using symbol "std:io" @print;

func (const CString in O).rank() -> UInt64 where [const owner O] { return 5:UInt64 }
func rank(text:const String in O) -> UInt64 where [const owner O] { return 3:UInt64 }
func read(text:const CString in A, left:const First in B, right:const Second in C) -> UInt64
    where [const owner A, const owner B, const owner C] {
    return text.rank() * 1000:UInt64 + right.rank() * 100:UInt64 + left.weight() * 10:UInt64 + rank(right)
}

behave @print(read("a", "b", "c"));
COD
first_text='using "./FirstText.cod" String as First;'
conflicting_text='using "./ConflictingText.cod" String as Other;'
repeated_text='using "./SecondText.cod" String as Second;
using "./RankFacade.cod" Ranked;'
for width in 32 64; do
    output=$("$booter" --ptr-bits "$width" --run "$stage/Accepted.cod")
    test "$output" = 9173
    for order in "$first_text"$'\n'"$repeated_text"$'\n'"$conflicting_text" "$conflicting_text"$'\n'"$first_text"; do
        printf '%s\n' "$order" >"$stage/Rejected.cod"
        if output=$("$booter" --ptr-bits "$width" --check-declarations "$stage/Rejected.cod" 2>&1); then
            printf 'Unexpected acceptance of conflicting String views\n%s\n' "$order" >&2
            exit 1
        fi
        [[ "$output" == *'selected String views define conflicting members'* &&
           "$output" == *'/FirstText.cod:2:'* && "$output" == *'/ConflictingText.cod:2:'* ]]
    done
done

worlds="$stage/worlds"
mkdir -- "$worlds"
cp -- "$source_dir"/public-cursor/{CursorPairs,OffsetUtf8,Start,Text,Traits}.cod "$worlds/"

cat >"$worlds/read.cod" <<'COD'
using "./CursorPairs.cod" pairs;

export func read() -> UInt64 {
    for { val left <- left_item, val right <- right_item } := pairs("ab", "cd") {
        if (left == "a":Rune && right == "c":Rune) return 41:UInt64;
        if (left == "b":Rune && right == "d":Rune) return 42:UInt64;
        return 0:UInt64
    };
    return 0:UInt64
}
COD
{ printf '%s\n' 'using "string" String;'; cat "$worlds/read.cod"; } >"$worlds/First.cod"
{ printf '%s\n' 'using "./OffsetUtf8.cod" String;'; cat "$worlds/read.cod"; } >"$worlds/Second.cod"
cat >"$worlds/Missing.cod" <<'COD'
using "./First.cod" read as warmed;

view PrivateCursor[owner O] {
    const ref source:const String in O,
    val index:UInt64,
}

func (const String in O).iter() -> PrivateCursor[O] where [const owner O] {
    return { self -> source, 0:UInt64 -> index }
}
COD
cat "$worlds/read.cod" >>"$worlds/Missing.cod"
cat >"$worlds/Rejected.cod" <<'COD'
using "./Missing.cod" read;
using symbol "std:io" @print;
behave @print(read());
COD

check_world_orders() {
    local order other expected output width
    for order in First Second; do
        other=Second
        expected=$'41\n42'
        if [[ "$order" == Second ]]; then other=First; expected=$'42\n41'; fi
        cat >"$worlds/Accepted.cod" <<COD
using "./$order.cod" read as first;
using "./$other.cod" read as second;
using symbol "std:io" @print;
behave @print(first());
behave @print(second());
COD
        for width in 32 64; do
            "$booter" --ptr-bits "$width" --check-declarations "$worlds/Accepted.cod"
            output=$("$booter" --ptr-bits "$width" --run "$worlds/Accepted.cod")
            test "$output" = "$expected"
        done
    done
}
check_world_orders
for width in 32 64; do
    if output=$("$booter" --ptr-bits "$width" --run "$worlds/Rejected.cod" 2>&1); then
        printf 'A private String member satisfied generic lookup after cache reuse\n' >&2
        exit 1
    fi
    [[ "$output" == *'/Missing.cod:'* && "$output" == *"could not prove the generic method's field operations"* ]]
done
# Reuse the two worlds above. The offset view starts at the end of "a".
# The fixed left cursor must still have a current element in both worlds.
for view in First Second; do
    text='"string"'
    if [[ "$view" == Second ]]; then text='"./OffsetUtf8.cod"'; fi
    cat >"$worlds/$view.cod" <<COD
using "./Start.cod" start
using "./Text.cod" String as TraversableText
using $text String
export func read() -> UInt64 { return start("a", "a") }
COD
done
sed '/using "string" String/d' "$worlds/Start.cod" >"$worlds/Unselected.cod"
sed 's/Start.cod/Unselected.cod/' "$worlds/First.cod" >"$worlds/Rejected.cod"
check_world_orders
for width in 32 64; do
    if output=$("$booter" --ptr-bits "$width" --run "$worlds/Rejected.cod" 2>&1); then
        printf 'The caller supplied a missing definition-side member\n' >&2
        exit 1
    fi
    [[ "$output" == *"could not prove the generic method's field operations"* ]]
done
printf 'Lexical records and named text receiver calls checked\n'
