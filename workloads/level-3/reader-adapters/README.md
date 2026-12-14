# Borrowing two different readers

The manifest reads a byte count and then consumes exactly that many bytes.
The operator file reads a rank, then a parenthesized spelling. Both need
a checked decimal value and an exact token. They disagree on what to
expect if the token is missing.

[Tokens.cod](Tokens.cod) is the entire shared implementation. It takes
the live session, source and diagnostic, returns a UInt64 and invokes
the current `@reject` on failure. The two scripts copy the same source
into independent module roots. No grammar needs to import the other
grammar's record, table or result types.

**Assessment for [#10](https://github.com/e-wrks/cod-effects/issues/10).**
This gives one place to maintain the two primitives. For these two
readers the free adapters are the smaller shared edit. The original
readers still take less code overall. The second reader pays for a
rejection boundary it previously got from sequencing combinators.
There is no public library API change in this trial.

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
* [Labelled Boolean](trials/labelled.diff) checks, then fails native
  lowering at 201:98. The two-valued hint argument names both policies
  at their uses without depending on a named Boolean send.
* [Ranked spelling](trials/ranked.diff) and its [subsequent edit](trials/ranked-inherit.diff)
  pass both sets of 34 observations and the tie cases. A Boolean on
  spelling decides whether to read a rank. This moves rank into the
  helper, needs another success result and still leaves commitment
  checks in both callers.
* [ProviderTest](trials/ProviderTest.cod) reduces another possible
  arrangement to a private view installed around a caller's supplier.
  The compiler still reports unproved supply at 7:15. No reader in
  this comparison relies on that path.

### Can the shared module take the entire view?

[Split the one-token reader](trials/split.sh) while keeping its driver
and activation together. The local reader ends at byte one. Exporting
Input, its factory and read fails at the exported read signature.
Exporting just the type and factory and keeping read local fails at
the `Input[S,P]` application. Inferring the factory result and leaving
it unused runs with cursor zero. Reading `it.session` directly in the
driver then fails on the first projection.

All three split readers should eventually end at one. This is a
separate compiler limit on importing a lexical record with source and
session owners. It needs no installed symbol or forwarded supplier.
The working Count operation borrows a closed record across modules.
For the two real grammars the five manifest helpers still project the
local context and the shared module receives explicit inputs.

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
rm -r -- "$scratch"
```

The two shared scripts take an optional booter path after `--shared`.
The manifest checks 15 policy observations, 15/21/21 statements for the
limits, copy and reordered alternatives and eight trivia inputs per edit.
It repeats 20 linked observations with the original alternatives on the
dynamic, shared free and method versions. The operator script checks 34
results before and after inheritance, the two tie cases and the extra
recovery input. These are behavior and authoring comparisons only.
