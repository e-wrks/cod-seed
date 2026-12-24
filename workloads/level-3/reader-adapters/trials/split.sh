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

mkdir provider
cursor() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --emit-c-provider "$1.cod" provider
    test -s provider/cod_providers.h && test -s provider/cod_providers.c
    rm provider/cod_providers.{h,c}
    "$booter" --run "$1.cod" > actual
    diff -u <(printf '%s\n' "$2") actual
}
refuse() {
    local flag status
    local args
    for flag in --check-declarations --run --emit-c-provider; do
        args=("$flag" "$1.cod")
        if [[ $flag == --emit-c-provider ]]; then args+=(provider); fi
        status=0
        "$booter" "${args[@]}" > actual 2>&1 || status=$?
        if ((status != 1 && status != 2)) || [[ -e provider/cod_providers.c ]] || ! grep -Fq "$2" actual; then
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
     /^proc exercise/i\proc relay(view p:Group[S,P]) -> void ∀[const owner S, owner P] { read(p) }
     s/    read(it)/    relay(it)/' Imported.cod > Through.cod
cursor Through 1
sed 's/Group\[S,P\]/Group[P,P]/;s/const owner S, owner P/owner P/' Through.cod > Solo.cod
sed 's/52:UInt8);/52:UInt8) in parsing;/' Solo.cod > Together.cod
cursor Together 1
# The bytes also live in parsing. First repeat P, then declare one position.
sed 's/ in S/ in P/g;s/const owner S, owner P/owner P/g;s/Input\[S,P\]/Input[P,P]/g' Tokens.cod > Paired.cod
sed 's/Tokens.cod/Paired.cod/' Same.cod > Repeated.cod
cursor Repeated 1
sed 's/owner S, owner P/owner P/;s/Input\[P,P\]/Input[P]/g' Paired.cod > Single.cod
sed 's/Tokens.cod/Single.cod/' Same.cod > SingleOwner.cod
cursor SingleOwner 1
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
     /proc exercise/i\proc consume(view p:Input[S,P]) -> UInt64 ∀[const owner S, owner P] { read(p); return 1:UInt64 }' Imported.cod > Escape.cod
refuse Escape 'cannot prove this call can enter after cleanup'

# The session is the second slot. Its offset belongs to state inside
# the live session, for named and borrowed views on either side of a split.
for name in View Local Projection Imported; do
    sed 's/return parsing.session/return it.session/' "$name.cod" > Nested.cod
    cursor Nested 1
done
nested_rule() {
    sed -e '/proc read(/s/ -> void/ -> UInt64/' \
        -e '/    expect_chunk/s/):void$/):void;\n    return it.session.state.offset/' \
        -e '/    return parsing.session/d;s/    read(it);/    return read(it)/' "$1.cod"
}
nested_rule View > Borrowed.cod
nested_rule Tokens > Rule.cod
nested_rule Imported | sed 's/Tokens.cod/Rule.cod/' > Public.cod
cursor Borrowed 1
cursor Public 1

# The extra input can precede or follow its view. An independent A can
# agree with S or use the other run. Repeated S or P must agree.
for role in P S A; do
    case $role in
        P) formal='ref diag:Diagnostic in P'; actual=parsing.issue; other=second.issue ;;
        S|A) formal="data_in:const SourceBytes in $role"; actual=source; other=extra ;;
    esac
    for order in first last; do
        view='view it:Input[S,P]'
        if [[ $order == first ]]; then
            inputs="$view, $formal"; call="it, $actual"; alternate="it, $other"
        else
            inputs="$formal, $view"; call="$actual, it"; alternate="$other, it"
        fi
        sed "s/view it:Input\\[S,P\\]/$inputs/" Tokens.cod > Shared.cod
        if [[ $role == P ]]; then
            sed -i 's/it.issue, "4"/diag, "4"/' Shared.cod
        else
            sed -i 's/it.bytes, it.issue/data_in, it.issue/' Shared.cod
            if [[ $role == A ]]; then
                sed -i '/export proc read/s/owner P\]/owner P, const owner A]/' Shared.cod
            fi
        fi
        sed -e 's/Tokens.cod/Shared.cod/' -e '/    view it :=/i\    own region second:ParseRun <- fresh_run(64:UInt64);\n    const ref extra = make SourceBytes(1:UInt64, 52:UInt8) in second;' \
            -e "s/read(it)/read($call)/" Imported.cod > Match.cod
        sed "s/read($call)/read($alternate)/" Match.cod > Alternate.cod
        cursor Match 1
        if [[ $role == A ]]; then cursor Alternate 1
        else refuse Alternate 'Alternate.cod:10:5: error: operand checking failed (code 6)'
        fi

        # Reverse the sends to both the factory and the consumer. The
        # separately labelled loan must still agree with the view role.
        label=data_in
        if [[ $role == P ]]; then label=diag; fi
        if [[ $order == first ]]; then
            reversed="$actual -> $label, it -> it"
        else
            reversed="it -> it, $actual -> $label"
        fi
        sed -e 's/input(source, parsing.session, parsing.issue)/input(parsing.issue -> issue, parsing.session -> session, source -> bytes)/' \
            -e "s/read($call)/read($reversed)/" Match.cod > Labelled.cod
        sed "s/$actual -> $label/$other -> $label/" Labelled.cod > OtherOwner.cod
        cursor Labelled 1
        if [[ $role == P && $order == first ]]; then
            sed "s/read($reversed)/read(it -> it)/" Labelled.cod > Incomplete.cod
            refuse Incomplete 'a required call argument is missing'
        fi
        if [[ $role == A ]]; then cursor OtherOwner 1
        else refuse OtherOwner 'OtherOwner.cod:10:5: error: operand checking failed (code 6)'
        fi
    done
done

cp "$here/Reading.cod" .
sed '/^func inspect/,/^}/s/return b.reading.amount/(b.reading.amount <- 31:UInt64):void; return b.reading.amount/' Reading.cod > Frozen.cod
refuse Frozen 'operand checking failed (code 7)'
sed 's/reading:Reading/reading:const Reading/; /    (b.reading.amount <-/d' Reading.cod > FrozenAlias.cod
refuse FrozenAlias 'operand checking failed (code 7)'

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
cursor Reading $'result region moved\n41\nresult region moved\n41'
echo 'Split parser, renamed relay, access, lifetime and movement matched'
