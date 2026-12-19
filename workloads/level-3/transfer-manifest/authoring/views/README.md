# One parser context, two ways to pass it

> **Current private replay.** Neither the explicit nor the installed view needs a rewind on the frame head. See [the staged library and comparison](../../../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/transfer-manifest/authoring/views).

The [explicit grammar](explicit/InlineFrame.cod) passes a lexical record
to each rule. The [dynamic grammar](dynamic/InlineFrame.cod) installs
the same record around the selected production. Both keep the limit and
the draft destination explicit. For example, the dynamic note body is

```cod
named(result.name, "note", "note name");
val size <- number(maximum, "note length", "note exceeds 3 bytes");
space();
token(":");
bytes(result.payload, size, "note byte")
```

The space *before* the colon belongs to the length lexeme. In
`note a 1 : x` the first space after the colon is the whole payload.
The trailing x prevents publication. For a frame, only the name,
opening bracket and following space are speculative. An absent bracket
permits an alias. A malformed count, missing close or short body
commits the frame. The manifest still owns the terminator and publication.

## What changed for the author

Both edits use [Reject.cod](../reject/Reject.cod) from 42e65ae unchanged.
The guard inside each observing combinator catches a child's synchronous
rejection before rollback or label processing. The runner installs a
final guard. A real exception still reaches its ordinary handler.
The trial assumes forward reads and explicit rewinds as in the
[original experiment](../reject/README.md#where-failure-goes).

| Written source | Four arguments | Explicit view | View symbol |
| --- | ---: | ---: | ---: |
| Imports, public types, context and factory, including spacing before named | 14 | 24 | 26 |
| Adapters before note | 5 | 23 | 23 |
| note / frame definitions | 9 / 15 | 8 / 14 | 8 / 14 |
| Bridge and runner, including spacing between definitions | 38 | 33 | 34 |
| Total lines including blanks | 81 | 102 | 105 |
| Whole context arguments in the two productions | 0 | 14 | 0 |
| Individual context arguments in the two productions | 43 | 3 | 3 |
| Individual context arguments in adapters | 3 | 15 | 15 |
| Additional shared Reject library | 84 | 84 | 84 |

Count physical lines from the declaration through its closing brace.
For the views, include the blank after note and frame with the bridge.
The [four-argument edit](../reject/README.md#whole-edits) uses two
modules. Here each complete InlineFrame module includes the two public
entries and the new local procedures. A view argument counts once,
and a selected component used as an argument counts once. Neither
includes formal parameter declarations.

The dynamic edit removes fourteen uses of p and seven repeated view
parameters and their owner clauses. The remaining three projections in
frame pass the session to rewind and the session and issue to described.
The adapters still project the inputs to ordinary library calls.
Adding two more adapters could hide the last projections at the cost of
another pair of supplier interfaces. The public entries each still pass
four inputs to read. It calls the factory once, passes the resulting
view to entered and supplies the run to complete. Both versions read
the cursor twice in read. The explicit runner passes p in two branches.
The dynamic runner adds one symbol declaration and one installation.

The [paired Megaparsec 9.8.3 edit](../limits.diff) takes seven lines
each for note and inlineFrame. Lines 71–103 of the resulting Reference.hs
include both plus frameName, payloadLength, limitedDecimal and counted.
Its do notation binds the length and uses it after a separator without
passing a parser context or a draft. Those 33 lines exclude types, imports
and common token readers. The corresponding CoD sections from named
through frame take 46 lines, including the blank between productions.
Both CoD edits keep the dependent step straight-line, with a larger
setup and explicit span destinations. The dynamic version has the
fewest repeated arguments of the three CoD bodies and the longest
complete edit. This is a source comparison. No optimization or timing
claim follows from it.

## The live borrow

The working contract after v0.4.0 is [Calls, Borrowing a lexical record](https://github.com/e-wrks/cod-lang/blob/32688b19c3649b34c69b875631a3fc70ea31ac05/spec/Calls.md#borrowing-a-lexical-record),
[Storage, Owner-qualified construction](https://github.com/e-wrks/cod-lang/blob/32688b19c3649b34c69b875631a3fc70ea31ac05/spec/Storage.md#owner-qualified-construction)
and [Borrowing a parser context](https://github.com/e-wrks/cod-lang/blob/32688b19c3649b34c69b875631a3fc70ea31ac05/design/SymbolicDynamicScope.md#borrowing-a-parser-context).

The source and line index share S. The run and diagnostic share P.
Their bindings are fixed, and the latter two targets are writable.
They qualify P for allocation through a writable view. The caller
must still have that authority. The dynamic installation is simply
`effect @parser = p`. It borrows the same slots. Each procedure uses
the current installation. The independent draft in N remains readable
after the parsing region closes.

- [Reentry](Reentry.cod) reads 2, then enters a second run on 4x. The
  same number procedure consumes 4 in the inner run and the end check
  leaves count and EOF at byte one. The driver checks restoration on
  normal exit, rejection crossing the installation and a real assertion.
  After growth through the restored view, the outer colon miss still
  has count and colon at one. Each run places the bytes in its own
  session region. The script also explicitly identifies S and P, and
  replaces the ordinary grow call with a view method. Each variant
  forces relocation at 32 and 64 regional bits.
- [Replay](Replay.cod) saves a procedure binding, advances the original
  cursor, then hides it. The saved call sees one and the current call
  sees zero. [Switch](Switch.cod) rebinds a mutable reference slot.
  [Counter](Counter.cod) updates an owner-free value slot through a method.
- [The controls](check.sh) reject rebinding fixed or readonly slots,
  borrowing through an unrelated result owner, missing or retiring
  installations, wrong operators, mismatched owners, and absent
  allocation authority on both a call and an installation.

This booter path uses module-local symbols, a local factory with up
to two distinct owner roles and synchronous view arguments. The parser's
product references are regional. Its source arrays can also use lexical
storage. The implementation keeps a stable slot address while regional
targets retain their locators and controllers. The language specifies
no particular address layout. This trial does not establish imported
view-symbol interfaces or general support for every lexical component.
The [earlier scalar-reference factory](../reject/Lexical.cod) remains
outside hosted layout support.

The [guarded reentry check](check.sh) replaces the outer check with
`run_rule(() => {{ colon() }}, parsing.session)`. The synchronous supplier
uses the installed parser. The test still observes both moves and both
41s. Removing the outer parser installation leaves an unproved supply.
An installation private to a different procedure remains a
[separate limit](../../../reader-adapters/trials/ProviderTest.cod).
The [shared view edit](../../../reader-adapters/whole/reentry.diff)
imports the type and factory, installs a module-local symbol and runs
the same restoration checks. It uses the same shared operations as
the two [reader edits](../../../reader-adapters/README.md#sharing-the-whole-view).

## Named operations

[Methods](Methods.cod) calls a procedure directly and through a view
symbol. A free operation of the same spelling returns 97. The selected
methods advance the original slot from 38 to 39 and then to 41. The
script checks a readonly query, reordered arguments and a deferred
update visible as 42 after return. It also turns number into a procedure
on Input, first with no argument and then with an explicit bound, and
checks the required rejection handler and allocation authority.

The [shared reader comparison](../../../reader-adapters) repeats the
inner and outer observations with the implementation used by the
operator reader. It also compares the actual manifest edits using free
helpers and methods. These receiver declarations are local to the
module that defines the lexical record.

## Repeat

Use the [manifest prerequisites](../README.md) and a built checkout.
Run from the repository root with a temporary directory on the build
volume. The movement observer uses Linux mremap.

```bash
here=workloads/level-3/transfer-manifest/authoring
bash "$here/views/check.sh"
bash "$here/reject/context/check.sh"
paper=$(mktemp -d)
git -C ../cod-effects archive 6719bea papers/examples/dependent-rules | tar -xC "$paper"
bash "$here/check.sh" "$paper/papers/examples/dependent-rules"
```

The last command compares the 15 choice and payload probes, all three
edits (15, 21 and 21 statements) and eight whitespace cases per edit.
It includes the earlier dependent, alternative, factored and rejection
trials. For each new grammar it then restores the three original
declaration alternatives and checks all 20 linked
[manifest observations](../../README.md) with their original expectations.
