# A number as an ordinary local

> **Current private replay.** The private driver retries a whole rejected rule. Explicit rewind remains a standalone checkpoint probe. See [the staged library and comparison](../../../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/transfer-manifest/authoring/reject).

In `note a 1 : x` the space after the colon is the one payload byte.
The trailing `x` prevents publication. The next declaration must still
parse. [Rules.cod](Rules.cod) reads the number and uses it after the
separator in both productions. Here is the entire note body.

```cod
named(source, run, issue, result.name, "note", "note name");
val size <- decimal(run, source, issue, maximum, "note length", "note exceeds 3 bytes");
skip_manifest_space(source, run);
expect(run, source, issue, ":");
payload(run, source, lines, issue, result.payload, size, "note byte")
```

The frame can fall back to an alias. Only its head through `[` and
following horizontal space is inside `rewind`. The label on the close
and the byte expectation still belong to the committed branch. Both
rules fill a draft. The surrounding manifest checks the terminator
before publishing a declaration.

## Where failure goes

[Reject.cod](Reject.cod) is a trial library beside the workload. Under
[CoD v0.4.0 Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#bottom-returning-here-symbols)
`behave @reject()` synchronously returns false from the nearest guard.
There is one symbol and each live child gets a fresh installation. The
parser keeps its failure details in the session and diagnostic.

- A guard returns **inside** each attempt, choice arm, label and recovery
  body. Its cleanup has finished and the enclosing installation is live
  when the ordinary pcl combinator sees the outcome. A remaining failure
  goes to that enclosing installation. A real exception keeps unwinding.
- Moving the guard outside the attempt skips rollback. The earlier
  [placement control](https://github.com/e-wrks/cod-effects/blob/6719bea/papers/examples/dependent-rules/Rewind.cod)
  gives 99/0/1/1. The fallback must restart at zero on `4`.
- [InlineFrame.cod](InlineFrame.cod) bridges two existing Boolean entry
  points. Its common runner saves the start, installs once in `entered`
  and observes the outcome after that scope ends. It records the draft's
  declaration span on success. There is no number callback, manual
  outcome reset, tail transfer or per-run allocation for rejection.
- Commitment here assumes forward token reads and explicit pcl rewinds.
  At each boundary a greater final offset commits the whole sequence,
  even if its last child failed empty. An unchanged offset on normal
  return gives empty success. Failure at that offset retains the child's
  outcome. Failing primitives must set it before rejecting. This rule
  would need separate evidence for an arbitrary cursor edit or a parser
  committing without movement. It does not replace pcl sequencing.

[Caller.cod](trials/Caller.cod) installs the rejection handler beside the
synchronous call. [Outer.cod](trials/Outer.cod) supplies it from the
enclosing procedure. Both return 41 through the inner guard. Invoking
`fail()` again after the guard reaches the restored handler (98 in Caller).
The manifest's one runner installation covers the incoming requirement.
The two stand-alone tests each include their own outer installation.

## Whole edits

Apply [limits.diff](../limits.diff) to the original manifest at 16e6c8e
and use the current ManifestTokens. The [driver](../check.sh) selects
the corresponding modules. Lines include imports, declarations and
blanks. Count identifier occurrences as actual arguments in bodies,
excluding formal declarations and field projections. Count reads of
`run.state.offset` separately. These are source counts, not run times.

| CoD source | Lines | run | issue | source | lines | Cursor reads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [#19 separate](../../InlineFrame.cod) | 59 | 22 | 17 | 16 | 2 | 4 |
| [#20 factored with decimal_then](https://github.com/e-wrks/cod-effects/blob/6719bea/papers/examples/dependent-rules/factored.diff) | 59 | 17 | 13 | 13 | 3 | 2 |
| [#20 entry](../entry/InlineFrame.cod) + [number](../entry/Number.cod) | 73 | 20 | 16 | 14 | 3 | 2 |
| Rules including types and named token adapter | 43 | 17 | 12 | 15 | 2 | 0 |
| Existing API bridge and runner | 38 | 6 | 5 | 5 | 5 | 2 |
| Both together | 81 | 23 | 17 | 20 | 7 | 2 |
| Separate reusable Reject module | 84 | 16 | 8 | 6 | 2 | 3 |

Within Rules the note and frame definitions take 9 and 15 lines.
The token adapter takes five. The remaining 14 cover imports, result
types and spacing. The bridge includes the policy selection, two
public signatures, one installation and the two span writes. The
84 lines include the policy-only end check and all tested combinators.
The previous readers use existing pcl helpers. All variants share the
unchanged token reader, session setup and downstream publication.

In the paired [Megaparsec 9.8.3 edit](../limits.diff), lines 71–103
of the resulting Reference.hs cover frameName, payloadLength,
limitedDecimal, counted, note and inlineFrame including intervening
blanks. The two productions occupy seven lines each. The five-line
`counted` binds the number, runs the supplied separator, then returns
the spanned bytes. It threads no explicit parsing arguments. Those
33 lines exclude module setup, data types and common token readers.
The CoD rule now has a comparably direct dependency on the number.
Its complete integration still repeats the context more than any
previous variant, especially the factored control.

See [borrowing the parser context](context/README.md) for the separate
loan tests, compiler limits and a proposed alternative for review.

## Repeat the comparison

From the built checkout with the [manifest prerequisites](../README.md),
use a temporary directory outside the checkout.

```bash
paper=$(mktemp -d)
git -C ../cod-effects archive 6719bea papers/examples/dependent-rules | tar -xC "$paper"
rules=$paper/papers/examples/dependent-rules
bash workloads/level-3/transfer-manifest/authoring/check.sh "$rules"
bash "$rules/check.sh" "$PWD" build/checked/bin/cod-booter
```

The six grammars agree on the 15 choice and payload observations,
15/21/21 statements and eight trivia rows per edit. The [observer](../Observe.cod)
checks names and payloads after the parse region closes. For the
20 linked observations, overlay Reject, Rules and InlineFrame on the
three-choice [manifest](../../README.md) at 0749907, preserving its
directory layout. The source and result can outlive the parse run.

- [Policies](Policies.cod) checks the same ten cursors as [Entry.hs](../entry/Entry.hs)
  plus a nested retry. On `4x` both paths leave the receiving variable
  at 99 because EOF failed. Alone the expectations are count and EOF.
  After the smaller limit the custom error small wins. The earlier
  callback test observed the delivered four before that EOF failure.
- [Boundaries](Boundaries.cod) commits the prefix of `@4x` at one after
  the attempt rewinds, with the colon error at two. Recovery registers
  once and reaches three. An empty right success preserves the left
  bracket hint for a subsequent colon miss. The trace 31/32/31/33/17/41
  checks cleanup before fallback, cleanup before an assertion handler
  with no retry, completion of the tests and restoration of the outer
  rejection handler.
