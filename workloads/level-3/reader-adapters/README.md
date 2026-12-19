# Borrowing two different readers

> **Current private replay.** The frame needs no author rewind. The expression fallback can now accept an isolated infixl as a name. See [the staged library and comparison](../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/reader-adapters).

The manifest reads a byte count and then consumes exactly that many bytes.
The operator file reads a rank, then a parenthesized spelling. Both need
a checked decimal value and an exact token. They disagree on what to
expect if the token is missing.

[Tokens.cod](Tokens.cod) shares the two primitives. It takes
the live session, source and diagnostic, returns a UInt64 and invokes
the current `@reject` on failure. The two scripts copy the same source
into independent module roots. No grammar needs to import the other
grammar's record, table or result types.

**Assessment for [#10](https://github.com/e-wrks/cod-effects/issues/10).**
[Sharing the whole view](#sharing-the-whole-view) removes two manifest
adapters and brings the first reader within one line of the original.
The operator reader has more setup and carries its own rejection
boundary. The two original grammars together still use fewer lines
and characters. All three options leave the library API unchanged.

## First reader

Apply [scope](scope.diff) to [Reject](../transfer-manifest/authoring/reject/Reject.cod)
and [manifest](manifest.diff) to the [dynamic reader](../transfer-manifest/authoring/views/dynamic/InlineFrame.cod).
The manifest chooses `Retain:DigitHint`. The production can say

```cod
val size <- number(maximum, "note length", "note exceeds 3 bytes");
space();
token(":");
bytes(result.payload, size, "note byte")
```

An adjacent miss keeps the length label alongside the colon. After a
space or tab only the colon remains. Space after the colon is payload.
The frame can rewind through the opening bracket. The count and body
stay outside that attempt. Entry installs a writable parser view and a
local rejection handler. The source is borrowed under S. Session and
diagnostic use P, while the caller keeps the resulting spans in N.
The original runner, rollback, label, completion and publication paths
remain in use.

The [method edit](methods.diff) replaces two of the five local helpers
with ordinary procedures on Parser. It calls `@parser.number(...)` and
`@parser.token(...)` on the same slots. Both use `self` to supply the
same explicit inputs to Tokens. This version needs four additional
owner mentions and six explicit receiver selections. Neither change
shortens the production.

[Reentry](reentry.diff) uses the shared procedures when a nested reader
diagnoses `4x` at byte one with count and EOF. After restoration and an
observed backing move, the outer reader still has 2 and reports count
and colon at byte one. The control includes normal return, rejection
crossing an installation and an assertion exception. The two regional
widths alternate between the runs. The [view checks](../transfer-manifest/authoring/views/check.sh)
also pass the direct and installed slots to the same generic operation.
The [knowhow controls](../../level-2/knowhow/views) exercise a different
reason to select an operation, when an independent caller chooses the
implementation. Neither reader needs that extra choice here.

## Second reader

Apply [operators](operators.diff) to [Reader](../operator-declarations/Reader.cod)
then [inherit](inherit.diff) to add `operator (<+>)`. The operator grammar
already passes its inputs explicitly. Only after matching a declaration
keyword does it install the rejection exit. On exit a deferred check
preserves commitment even if the next primitive failed empty.

```cod
val rank <- bounded(run, input, issue, 18446744073709551615:UInt64, "rank", "rank overflow", Omit:DigitHint);
spelling(input, run, issue, row);
row.rank <- rank
```

Omitting the continuation hint preserves the original `false -> hint`
policy. Spaces, operator byte runs and the vocabulary remain local.
The existing publication step waits for the terminator. Reuse and
conflicts retain the first declaration, and a fresh file gets an empty
table. The inheritance edit reuses spelling with no rank. The caller
must repeat the exit and commitment check for that new branch.

[Extra recovery input](recovery.input) pins nine results for the
original and both changed CoD readers. The [CoD output](recovery.expected)
and [Megaparsec output](recovery.hs.expected) agree on locations,
subsequent trees and the original site of the conflicting declaration.
Three diagnostics differ already in the original readers.

| Byte | CoD | Megaparsec 9.8.3 |
| ---: | --- | --- |
| 6 | rank | integer |
| 15 | `(` | `(`, digit |
| 39 | `)` | `)`, operator |

## Cost at the actual edit sites

Each entry counts nonblank lines and characters including indentation,
excluding comment-only lines and line endings. Include signatures,
braces, imports, owner clauses and helpers. The manifest subtotal uses
InlineFrame, Reject and ManifestTokens. Its unchanged outer driver,
other alternatives, library, native glue and probes are outside that
subtotal. The operator reader includes its whole CoD file. Its renderer
and link harness are unchanged.

| Source | Original lines / characters | Shared free | Shared with manifest methods |
| --- | ---: | ---: | ---: |
| Tokens paid once | 0 | 21 / 1045 | 21 / 1045 |
| InlineFrame | 90 / 4028 | 91 / 4081 | 91 / 4183 |
| Reject | 70 / 3831 | 59 / 3127 | 59 / 3127 |
| ManifestTokens | 40 / 2262 | 40 / 2262 | 40 / 2262 |
| First reader including setup | 200 / 10121 | 211 / 10515 | 211 / 10617 |
| Second reader before inheritance | 402 / 18445 | 407 / 18481 | 407 / 18481 |
| Second reader after inheritance | 414 / 19081 | 423 / 19281 | 423 / 19281 |

Tokens spends six lines on imports and declarations, eleven on the
decimal and four on the token. It has seven owner mentions. The free
manifest edit spends eleven lines on imports and public types, eleven
on context, factory and symbol, eighteen on five helpers, eight on
note and fourteen on frame. The remaining 29 cover entry, result
publication and public calls. Its 29 owner mentions and 18 context
projections remain. The operator file adds two imports. Its spelling,
rejection and declaration block goes from 41 lines to 44. The whole
file keeps its 46 owner mentions. Adding inheritance costs 16 lines
instead of 12, including one new choice arm in each version.

The [Megaparsec operator grammar](https://github.com/e-wrks/cod-effects/blob/6719bea3e825dd2bb7a8e1b1a197c7412997f915/papers/examples/grammar-authoring/Operators.hs)
uses `rank <- lexeme L.decimal` and `between`. Its declaration takes 11
lines, inheritance seven and its full file grows from 133 lines to 140.
Its Integer ranks have no UInt64 ceiling. The [manifest limits edit](../transfer-manifest/authoring/limits.diff)
uses `size <- number` inside `counted`. The three length and body helpers
take 12 lines and note and frame take seven each. Reference.hs has 307
lines including independent probes and a driver. These are different
harnesses. Compare the actual rule edits and supporting definitions
before drawing conclusions from file sizes.

## Alternatives

Each trial diff starts from Tokens and the operator reader **after**
operators.diff and **before** inherit.diff. Apply each in a fresh copy.

* [Capturing the session](trials/captured.diff) would commit directly
  in the installed exit. The booter rejects the capture at 196:30.
* [Labelled Boolean](trials/labelled.diff) sends `false -> hint` after
  the borrowed inputs to `bounded`. Before imported loans used the
  selected labels it passed checking and failed lowering at 201:98.
  Run `--labelled` to compare this version with the same reference
  before and after adding inheritance. The shared reader retains
  `DigitHint` to name the two policies.
* [Ranked spelling](trials/ranked.diff) and its [subsequent edit](trials/ranked-inherit.diff)
  pass both sets of 34 observations and the tie cases. A Boolean on
  spelling decides whether to read a rank. This moves rank into the
  helper, needs another success result and still leaves commitment
  checks in both callers.
* [ProviderTest](trials/ProviderTest.cod) reduces another possible
  arrangement to a private view installed around a caller's supplier.
  The compiler still reports unproved supply at 7:15. No reader in
  this comparison relies on that path.

## Sharing the whole view

The [initial module split](https://github.com/e-wrks/cod-seed/blob/ccda243/workloads/level-3/reader-adapters/trials/split.sh)
stopped at the exported procedure signature, the imported application
or the first projection. The [current split](trials/split.sh) checks
all three paths. Imported, Local and Projection each consume `4` and
stop at one. An unused factory result leaves the cursor at zero.
A renamed relay and a common region work, including a move of both
the input and parser storage. A second factory with identical fields
still defines a different view. The test also checks the readonly
source, required authority in P, an equality constraint on S and P,
and the lifetime of the lexical slots across a proposed tail transfer.

[The shared module](whole/Tokens.cod) now defines a three-slot Parser,
its factory, the rejection symbol, both hint policies and both operations.
The factory can borrow under const owners. The operations need allocation
authority in P. The source stays readonly in S. This follows the
[working view rules](https://github.com/e-wrks/cod-lang/blob/32688b19c3649b34c69b875631a3fc70ea31ac05/spec/Calls.md#borrowing-a-lexical-record).
The imported profile covers one such view with two owner parameters.
A separate diagnostic in P or source in S must agree with the corresponding
slot in either parameter order. An independent source role A can use
the same region or another one. These are checks at each call. Sharing
a region grants no additional authority.

[Reading](trials/Reading.cod) distinguishes the second field (41)
from its neighbor (9). After moving the region, a field read, a grouped
read, a method and a local alias must all see the same target. Writes
through the slot and through the alias must reach the original. The
split script checks both regional widths and rejects writes through
a readonly view or a readonly target.

The [manifest edit](whole/manifest.diff) starts from the
[explicit version](../transfer-manifest/authoring/views/explicit/InlineFrame.cod)
with the same [scope edit](scope.diff). The line index belongs only to
the manifest. Passing it separately keeps it out of the common view.
The result stays in N. Three helpers for names, spaces and payloads
remain. Note and frame call `bounded(p, ..., Retain:DigitHint)` and
`expect(p, ...)` directly. The [reentry edit](whole/reentry.diff)
also passes the installed view to these operations, including after
inner rejection, normal completion and an exception.

The [operator edit](whole/operators.diff) makes the view after the keyword
matches. Rank uses `Omit`, preserving the exact expected set. Spelling
keeps the local whitespace and operator-byte policies. The whole-view
test applies the [direct nested projection](whole/nested.diff) before
[adding inheritance](whole/inherit.diff). Both reads now use
`p.run.state.offset`. The new branch constructs its own view and
reuses spelling without reading a rank.

| Complete edit | Original | Shared primitives | Shared view |
| --- | ---: | ---: | ---: |
| Tokens once | 0 | 21 / 1045 | 30 / 1318 |
| InlineFrame | 90 / 4028 | 91 / 4081 | 72 / 3582 |
| Reject and ManifestTokens | 110 / 6093 | 99 / 5389 | 99 / 5389 |
| First reader with setup | 200 / 10121 | 211 / 10515 | 201 / 10289 |
| Second reader before inheritance | 402 / 18445 | 407 / 18481 | 408 / 18448 |
| Added inheritance | 12 / 636 | 16 / 800 | 17 / 830 |
| Both after inheritance | 614 / 29202 | 634 / 29796 | 626 / 29567 |

The same counting convention applies. The common module mentions
`owner` 11 times and projects the view nine times. InlineFrame has
30 owner mentions and 11 projections, with eight lines for note and
14 for frame. Its three helpers take 11 lines. The second reader
has 46 owner mentions and 13 projections before inheritance. Adding
inheritance brings the owner count to 49. The [previous cursor helper](https://github.com/e-wrks/cod-seed/tree/aaebf2c/workloads/level-3/reader-adapters/whole)
cost one additional line and 90 characters across the edited reader.
Sharing projections now saves eight lines over sharing only the primitives
across both edited files. The second grammar alone pays two more lines. The result depends
on which reader absorbs setup and how often each operation is used.

## Reproduce

Use a built checkout with the historical revisions available, Bash,
Python 3, patch, GHC with Megaparsec 9.8.3 and a sibling cod-effects
checkout. The relocation check uses Linux mremap. From the repository
root run the following with temporary space on the build volume.

```bash
scratch=$(mktemp -d)
git -C ../cod-effects archive 6719bea3e825dd2bb7a8e1b1a197c7412997f915 \
    papers/examples/grammar-authoring papers/examples/dependent-rules | tar -xC "$scratch"
examples=$scratch/papers/examples
manifest=workloads/level-3/transfer-manifest/authoring
bash workloads/level-2/knowhow/views/check.sh
bash workloads/level-3/reader-adapters/trials/split.sh
bash "$manifest/views/check.sh"
bash "$manifest/check.sh" "$examples/dependent-rules" --shared
bash workloads/level-3/operator-declarations/check.sh "$examples/grammar-authoring" --shared
bash workloads/level-3/operator-declarations/check.sh "$examples/grammar-authoring" --labelled
bash workloads/level-3/operator-declarations/check.sh "$examples/grammar-authoring" --whole
rm -r -- "$scratch"
```

The scripts take an optional booter path after the choice of reader.
The manifest checks 15 policy observations, 15/21/21 statements for the
limits, copy and reordered alternatives and eight trivia inputs per edit.
It repeats 20 linked observations with the original alternatives on the
dynamic, shared free, method and shared view versions. The operator script checks 34
results before and after inheritance, the two tie cases and the extra
recovery input. These are behavior and authoring comparisons only.
