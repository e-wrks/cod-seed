#!/usr/bin/env bash
# Local lexical views and a parser activation using its caller's slots.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../../../.."
booter=$(realpath "${1:-build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/parser-views.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
cp "$here"/*.cod "$here/../reject/Reject.cod" "$stage/"
cd "$stage"

accept() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > actual
    diff -u <(printf '%s\n' "$2") actual
}

refuse() {
    local mode status
    for mode in --check-declarations --run; do
        if "$booter" "$mode" "$1.cod" > actual 2>&1; then
            echo "Unexpected acceptance of $1 ($mode)" >&2
            exit 1
        else
            status=$?
        fi
        if (( status > 2 )) || ! grep -Fq "$1.cod:" actual || ! grep -Fq "$2" actual; then
            cat actual >&2
            exit 1
        fi
    done
}

accept Counter 41
accept Replay 1
accept Switch 1
sed 's/@choice:Choice/@choice:const Choice/; /^proc change()/,/^}/d; /    change();/d' Switch.cod > Peek.cod
accept Peek 2
sed 's/    ref selected/    const ref selected/' Switch.cod > Fixed.cod
sed 's/@choice:Choice/@choice:const Choice/' Switch.cod > Locked.cod
sed '/^proc test/i proc escape(other:const String in S) -> ref const String in S where [const owner S] { return @choice.next }' Switch.cod > Escape.cod
refuse Fixed '15:6:'
refuse Locked '15:6:'
refuse Escape 'does not retain its declared owner'

sed 's/effect @count = it/effect @count <- it/' Counter.cod > Bits.cod
sed 's/effect @count = it/effect @count := it/' Counter.cod > Fresh.cod
sed '/effect @count = it/d' Counter.cod > Missing.cod
sed '/^proc run/i proc consume() -> UInt64 { return @count.n }
     /    @count.advance();/c\    effect return consume()
     /return it.n/d' Counter.cod > Retire.cod
sed 's/view symbol @count:Count;/view Quantity { val n:UInt64 }\nview symbol @count:Quantity;/;s/@count.advance();/@count.n <- 17:UInt64;/' Counter.cod > Foreign.cod
sed '/^proc run/i func visible() -> UInt64 { return @count.n }' Counter.cod > PureRead.cod
refuse Foreign '9:5:'
refuse PureRead '6:35:'
refuse Bits 'effect operator'
refuse Fresh '8:19:'
refuse Missing 'supply is unproved'
refuse Retire 'supply is unproved'

cp "$here/../entry/trials/View.cod" Read.cod
accept Read 1
sed '/^proc exercise/i proc relay(view ctx:Input[S,P]) -> void where [const owner S, const owner P] { read(ctx) }' Read.cod > DeniedCall.cod
sed '/^proc read/i view symbol @parser:Input[S,P] where [const owner S, owner P];' Read.cod > Base.cod
sed '/^proc exercise/i proc install(view ctx:Input[S,P]) -> void where [const owner S, const owner P] { effect @parser = ctx }' Base.cod > DeniedInstall.cod
sed 's/@parser:Input\[S,P\] where \[const owner S, owner P\]/@parser:Input[P,P] where [owner P]/;s/    read(it);/    effect @parser = it;/' Base.cod > Split.cod
sed 's/@parser:Input/@parser:const Input/' Base.cod > Readonly.cod
sed 's/where \[const owner S, owner P\];/where [owner S, owner P];/' Base.cod > WrongRole.cod
refuse DeniedCall 'const owner cannot supply'
refuse DeniedInstall 'const owner cannot supply'
refuse Split 'operand checking failed (code 6)'
refuse Readonly 'requires a writable-target input'
refuse WrongRole 'requires a writable-target input'

# Force the backing to move even when the host would grow it in place.
export VIEW_CLANG
VIEW_CLANG=$(realpath "$(dirname "$booter")/clang")
"$VIEW_CLANG" -c "$here/../../../fixity-expressions/observe_move.c" -o "$stage/move.o"
cat > link <<'LINK'
#!/bin/sh
exec "$VIEW_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "$@" "$TMPDIR/move.o"
LINK
chmod +x link
export CC=$stage/link
moves=$'result region moved\n41\nresult region moved\n41'
accept Reentry "$moves"
sed 's/{ complete,/{ run_rule, complete,/;s/complete(parsing.session, 0:UInt64, read_end(false))/run_rule(() => {{ colon() }}, parsing.session)/' Reentry.cod > Guarded.cod
accept Guarded "$moves"
sed '/effect @parser = original/d' Guarded.cod > Unbound.cod
refuse Unbound 'supply is unproved'
sed 's/@parser:Input\[S,P\] where \[const owner S, owner P\]/@parser:Input[P,P] where [owner P]/' Reentry.cod > Same.cod
accept Same "$moves"
sed 's/proc grow(view p:Input\[S,P\])/func Input[S,P].grow()/;s/grow(@parser)/@parser.grow()/' Reentry.cod > Member.cod
accept Member "$moves"
echo 'View slots, replay, role checks, reentry and forced movement matched'

accept Methods 41
sed 's/func Count.advance/proc Count.advance/' Counter.cod > Advance.cod
accept Advance 41
sed 's/func peek/proc peek/;s/it.read/it.advance/' Methods.cod > Frozen.cod
refuse Frozen 'operand checking failed (code 7)'
sed 's/func peek(view it:const/func peek(view it:/;s/it.read/it.advance/' Methods.cod > WrongKind.cod
refuse WrongKind 'a function cannot invoke a procedure'
sed -e 's/proc number() -> UInt64 {/proc Input[S,P].number() -> UInt64 where [const owner S, owner P] {/' \
    -e '/return decimal/s/@parser\./self./g' -e 's/assert number()/assert @parser.number()/' \
    -e 's/val n <- number()/val n <- original.number()/' Reentry.cod > Number.cod
accept Number "$moves"
sed -e 's/\.number() ->/.number(limit:UInt64) ->/' -e 's/@parser.number()/@parser.number(4:UInt64)/' \
    -e 's/original.number()/original.number(2:UInt64)/' -e '/return decimal/s/4:UInt64, "count"/limit, "count"/' Number.cod > Limited.cod
accept Limited "$moves"
sed '/^proc grow/i proc limited(view ctx:Input[S,P]) -> UInt64 where [const owner S, const owner P] { return ctx.number(4:UInt64) }' Limited.cod > DeniedMember.cod
refuse DeniedMember 'const owner cannot supply'
sed '/effect @reject = () => { return 0:UInt64 }/d' Limited.cod > Absent.cod
refuse Absent 'no installed here symbol'
echo 'Direct and installed method calls, access, selection and the required rejection handler matched'
sed -e 's/proc Count.advance(n:/proc Count.advance(a:UInt64, n:/' \
    -e 's/self.n + n/self.n + n + a * 10:UInt64/' \
    -e 's/it.advance(1:UInt64)/it.advance(1:UInt64 -> n, 0:UInt64 -> a)/' \
    -e 's/@count.advance(2:UInt64)/@count.advance(2:UInt64 -> n, 0:UInt64 -> a)/' Methods.cod > Reordered.cod
accept Reordered 41
sed 's/ -> a)/ -> unknown)/' Reordered.cod > BadLabel.cod
refuse BadLabel 'no parameter with this label'
sed -e 's/advance(1:UInt64)/advance(1)/;s/advance(2:UInt64)/advance(2)/' \
    -e '/^proc run/i const proc Count.status() -> UInt64 { return self.n }\nproc Count.later(n:UInt64) -> UInt64 { defer { self.n <- self.n + n }; return self.n }' \
    -e 's/return peek(it)/assert it.later(1) == 41:UInt64; return @count.status()/' Methods.cod > Cleanup.cod
accept Cleanup 42

adapters=$here/../../../reader-adapters
cp "$adapters/Tokens.cod" .
for edit in scope reentry; do
    patch -s -p1 --fuzz=0 < "$adapters/$edit.diff"
done
accept Reentry "$moves"
echo 'Shared adapter restored the outer session and hints after reentry'

# A repeated generic view borrows the same group directly and through
# the installed symbol. No caller owner becomes an extra parameter.
cp "$here/../../../../level-2/knowhow/views/Plain.cod" .
sed -e '1i using "./Plain.cod" {relay, two}' \
    -e '/    effect @parser = original;/a\    assert relay(@parser) == 41:UInt64;\n    assert two(original, @parser) == 41:UInt64;' \
    Reentry.cod > Carry.cod
accept Carry "$moves"

cp "$here/Reentry.cod" "$adapters/whole/Tokens.cod" .
patch -s -p1 --fuzz=0 < "$adapters/whole/reentry.diff"
accept Reentry "$moves"
echo 'Imported view restored the outer parser and hints across both owner widths'
