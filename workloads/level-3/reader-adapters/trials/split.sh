#!/usr/bin/env bash
# Compare a module split on one parser view with independent S and P roles.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../../build/checked/bin/cod-booter}")
scratch=$(mktemp -d "${TMPDIR:-/tmp}/split-view.XXXXXXXX")
trap 'rm -r -- "$scratch"' EXIT
cp "$here/../../transfer-manifest/authoring/entry/trials/View.cod" "$scratch"
cd "$scratch"

sed -e '/^proc exercise/,$d' -e '/@print/d' -e 's/^view Input/export view Input/;s/^func input/export func input/;s/^proc read/export proc read/' View.cod > Tokens.cod
{
  head -2 View.cod
  echo 'using "./Tokens.cod" {Input, input, read};'
  sed -n '/^proc exercise/,$p' View.cod
} > Imported.cod
sed '/^export proc read/,$d' Tokens.cod > Factory.cod
{
  head -2 View.cod
  echo 'using "./Factory.cod" {Input, input};'
  sed -n '/^proc read/,$p' View.cod
} > Local.cod
sed -e 's/Tokens.cod/Factory.cod/;s/Input, input, read/Input, input/;/    read(it);/d' Imported.cod > Unused.cod
sed -e '/    view it :=/a\    expect_chunk(it.session, it.bytes, it.issue, "4"):void;' Unused.cod > Projection.cod

cursor() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > actual
    diff -u <(printf '%s\n' "$2") actual
}
refuse() {
    local flag status
    for flag in --check-declarations --run; do
        status=0
        "$booter" "$flag" "$1.cod" > actual 2>&1 || status=$?
        if ((status != 1 && status != 2)) || ! grep -Fq "$2" actual; then
            echo "Recheck $1 ($flag, status $status)" >&2
            cat actual >&2
            exit 1
        fi
    done
}
cursor View 1
cursor Unused 0
cursor Imported 1
cursor Local 1
cursor Projection 1
# Identical components from the other factory do not change nominal identity.
sed 's/Tokens.cod" {Input, input, read}/Factory.cod" {Input, input};\nusing ".\/Tokens.cod" read/' Imported.cod > Other.cod
refuse Other 'operand checking failed (code 2)'
sed 's/52:UInt8);/52:UInt8) in parsing;/' Imported.cod > Same.cod
cursor Same 1
sed 's/{Input, input, read}/{Input as Group, input, read}/
     /^proc exercise/i\proc relay(view p:Group[S,P]) -> void where {const owner S, owner P} { read(p) }
     s/    read(it)/    relay(it)/' Imported.cod > Through.cod
cursor Through 1
sed 's/Group\[S,P\]/Group[P,P]/;s/const owner S, owner P/owner P/' Through.cod > Solo.cod
sed 's/52:UInt8);/52:UInt8) in parsing;/' Solo.cod > Together.cod
cursor Together 1
refuse Solo 'operand checking failed (code 6)'
sed 's/const owner S, owner P/const owner S, const owner P/' Through.cod > Denied.cod
sed 's/const owner S, owner P/owner S, owner P/' Through.cod > DeniedS.cod
sed 's/view p:Group/view p:const Group/' Through.cod > Readonly.cod
refuse Denied 'const owner cannot supply'
refuse DeniedS 'writable-target input'
refuse Readonly 'writable-target input'
sed 's/    read(it);/    it.bytes[0:UInt64] <- 51:UInt8;/' Imported.cod > WriteSource.cod
refuse WriteSource 'operand checking failed (code 7)'
sed 's/    read(it);/    effect return consume(it);/
     /return parsing.session.state.offset/d
     /proc exercise/i\proc consume(view p:Input[S,P]) -> UInt64 where {const owner S, owner P} { read(p); return 1:UInt64 }' Imported.cod > Escape.cod
refuse Escape 'cannot prove this call can enter after cleanup'

# Both the source and the parser storage move before the imported read.
export VIEW_CLANG
VIEW_CLANG=$(realpath "$(dirname "$booter")/clang")
"$VIEW_CLANG" -c "$here/../../fixity-expressions/observe_move.c" -o "$scratch/move.o"
cat > link <<'LINK'
#!/bin/sh
exec "$VIEW_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "$@" "$PWD/move.o"
LINK
chmod +x link
export CC=$scratch/link
sed 's/exercise()/exercise(width:UInt64)/;s/fresh_run(64:UInt64)/fresh_run(width)/
     /    read(it);/i\    const ref extra = make SourceBytes(1048576:UInt64, 17:UInt8) in parsing;
     /^behave/c\behave @print(exercise(32:UInt64));\nbehave @print(exercise(64:UInt64));' Same.cod > Move.cod
cursor Move $'result region moved\n1\nresult region moved\n1'
echo 'Split parser, renamed relay, access, lifetime and movement matched'
