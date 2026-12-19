# One number parser in three positions

> **Current private replay.** The nested fallback starts from entry. Exhaustion on 4x keeps the error at 1 and restores 0. See [the staged library and comparison](../../../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/transfer-manifest/authoring/entry).

**The same rule works alone, after a failed alternative and after a prefix.**
The caller expresses choice or sequence and never resets the session. The
context savings are smaller. Including the reusable number helper, this edit
removes five mentions of the session or diagnostic at a cost of fourteen
additional lines. Keep the experiment local for review.

This is a complete alternative to [the two-limit grammar at 5f04724](https://github.com/e-wrks/cod-seed/blob/5f04724/workloads/level-3/transfer-manifest/InlineFrame.cod)
from [the interim comparison](https://github.com/e-wrks/cod-effects/blob/1874d95/papers/AuthoringComposableParsers.md#starting-an-alternative).
It uses [CoD v0.4.0 parser composition](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md)
and the existing public library. No new API is installed.

## Who starts the next parser?

[Number.cod](Number.cod) reads the number at the current cursor. Only a
successful read calls `continue_with` to deliver its UInt64 to the supplied
body. In the earlier `decimal_then`, the first `continue_with` also gated
the number itself. That was useful after a prefix but inherited the failed
left arm when used directly on the right of a choice.

[CheckEntry.cod](CheckEntry.cod) passes the same `larger` rule to
`ordered_choice` and `sequence_with_diagnostics`. The latter invokes its
right operand only after a successful prefix and retains the prefix's
consumption. No caller inspects the session to decide whether to run
`larger`. Its `seen` variable records delivery for the test, including a
delivery followed by a failed EOF check. It is never a published result.

The corresponding [Megaparsec 9.8.3 code](Entry.hs) uses the number
lexeme from the [limits edit](../limits.diff).

```haskell
let small = limitedDecimal 3 "count" "small"
    larger = limitedDecimal 4 "count" "large" <* eof
    alternative = try small <|> larger
    prefixed = byte '[' *> larger
```

| Rule and input | Cursor | Result |
| --- | ---: | --- |
| Larger alone or alternative on `4` | 1 | Accept 4 once |
| Alternative on `3` | 1 | Accept 3 in the first arm |
| Prefixed on `[4` | 2 | Accept 4 once |
| Prefixed on `4` | 0 | Empty failure expecting `[`, skip the valid digit |
| Require `@` then the prefixed rule on `@4` | 1 | Consumed failure expecting `[`, skip the valid digit |
| Prefixed on `[x` | 1 | Consumed failure expecting count |
| Alternative on `x` | 0 | Empty failure expecting count |
| Alternative on `4x` | 1 | The smaller arm's custom error `small` survives the tie |
| Larger alone on `4x` | 1 | Expect count and end of input |

The last row enables the digit hint in both readers. The earlier
[no-hint policy](https://github.com/e-wrks/cod-seed/blob/3c8a934/workloads/level-3/transfer-manifest/authoring/entry/CheckEntry.cod)
expected only EOF there. On reentry the CoD observer retries `4` inside a
live outer receiver for `2`. The outer value and cursor survive. Its error
still expects count and a colon. There is no shared or installed context.

## The production and the supporting work

In [InlineFrame.cod](InlineFrame.cod), `counted` lends the head the name
field of an unpublished draft. A successful head enables the number. The
number's receiver uses `size` for the indexed payload after the supplied
delimiter. The name is a typed ByteSpan output place. The count is an
independent input to the next action. These are different handoffs.

Only the frame head through the opening bracket and its infallible trivia
is attempted. Short-circuiting skips the bracket when the name fails.
The attempt rewinds either failure. The closing bracket and payload stay
outside. After the number, trivia contributes its consumption so that
`1x` keeps the digit hint and `1 x` drops it. The colon consumes no
following whitespace. The enclosing declaration publishes the draft only
after the terminator.

Counts below include signatures and file totals include imports, types and
blank lines. As [before](../Dependent.md), count whole-word occurrences in
procedure bodies, including cursor reads. This measures written work,
not execution speed.

| InlineFrame version | Lines | run | issue | source | lines argument |
| --- | ---: | ---: | ---: | ---: | ---: |
| 5f04724 | 59 | 26 | 17 | 16 | 2 |
| Shared count, separate head and separator | 70 | 25 | 18 | 16 | 3 |
| Shared trivia, typed name, separate head | 64 | 22 | 16 | 14 | 3 |
| Inline attempted head | 62 | 20 | 14 | 13 | 3 |
| Additional Number module for each trial | 11 | 2 | 2 | 1 | 0 |

The note goes from 14 lines to eight. The frame goes from 13 plus the
seven-line head and nine-line separator to 20. Both now pay for the shared
18-line `counted` declaration with two suppliers, nine ordinary arguments
and six owner roles. The numeric helper adds one temporary and a separate
hint spelling. The whole change including that module takes 73 lines.
Across all four context names the total falls from 61 to 55. No new
per-run object or span allocation is required. The existing manifest
tokens, revision, line index, run and declaration arena are unchanged.

In the patched Reference.hs the two seven-line productions share the
five-line `counted` helper. Its `do` binds `size <- number`, runs the
separator and passes the size to `count`. The number parser itself is
replaceable. The CoD helper fixes the decimal reader and takes its policy.
CoD still threads the context through the head and delimiter, and the
reader supplies output storage. Fewer repeated names alone give little
reason to make this exact factoring a library convention.

## Reproduction and limits

Run [the comparison script](../check.sh) from a built checkout with GHC,
Megaparsec 9.8.3, Python 3 and GNU patch. Point `examples` at the archived
[papers/examples](https://github.com/e-wrks/cod-effects/tree/1874d95/papers/examples)
from cod-effects 1874d95. The second command repeats the old 1/0/1/1 and
99/0/1/1 controls against their pinned library.

```sh
m=workloads/level-3/transfer-manifest
bash "$m/authoring/check.sh" "$examples/dependent-rules"
bash "$examples/dependent-rules/check.sh" "$PWD" "$PWD/build/checked/bin/cod-booter"
```

The script runs the policy checks and compares ten cursors. Each language
checks its own results and diagnostic expectations. CoD also asserts
consumption, callback delivery and the nested retry. The policy observers
including their rules cost 141 CoD lines and 36 Haskell lines. The shared
manifest observers gained eight lines checking preservation of the previous
name on rejection and the name boundary after session closure.

The four grammars agree on the 15 scope and payload observations, the
15/21/21 declaration edits and eight trivia rows per edit. To repeat the
20 integrated observations, stage a Git archive of 5f04724's three-choice
manifest, copy just Number.cod and InlineFrame.cod from this directory
over it and use the [source driver](../../README.md). Preserve the
workloads/level-3 directory depth and the relative link to booter.

For the 64-line trial apply [head.diff](trials/head.diff) to a copy of
this directory's InlineFrame.cod with `patch -p1 --fuzz=0`. Then apply
[split.diff](trials/split.diff) for the 70-line trial. Both passed the 15
observations. Passing `delimiter` directly to `continue_with` in the
shared-trivia trial hit an unsupported import signature. The explicit
forwarding supplier in the working source counts toward the edit.

Two smaller attempts to bundle the context stopped on the installed
checked booter at 18d11f6. Use `--check-declarations` on each.

- [View.cod](trials/View.cod) borrows input, session and issue together.
  The reader fails at 15:61 on authority to allocate through P.
- [Pair.cod](trials/Pair.cod) would keep two required references in P
  with the source still in S. The formal hits the product storage limit
  at 6:11. The extra regional object would also need a lifetime policy.

The [later view trial](../views/README.md) exercises the lexical bundle
under the subsequent language rules.
The trial keeps the original owner roles and checks. See
[lexical records](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#lexical-records)
and [owner-qualified construction](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#owner-qualified-construction).
