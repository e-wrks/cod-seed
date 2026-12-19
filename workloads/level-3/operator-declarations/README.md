# A declaration changes the next expression

> **Current private replay.** The staged reader owns a visible grammar prefix per run. Choice rolls it back with the cursor after any ordinary failure. See [the staged library and comparison](../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/operator-declarations).

[Compare the complete authoring changes, costs and verification](Authoring.md).

This staged pcl client reads the [reduced input language](https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/AuthoringComposableParsers.md#a-small-language-for-the-comparison).
The [baseline](https://github.com/e-wrks/cod-seed/tree/119ffe1/workloads/level-3/operator-declarations) uses the public loop from d1b01a6 and the installed checker at 18d11f6.
This revision uses the same compiler with the candidate library. Use the root build and selfcheck, GHC with Megaparsec 9.8.3, Python 3,
Bash and GNU patch. From the repository root, with a local cod-effects checkout
containing the paper revision and a fresh writable scratch directory in `$stage`, run

```sh
git -C ../cod-effects archive eaa1ac6403e6e6000013d7d247849b2d96c3e4e0 \
    papers/examples/grammar-authoring | tar -xC "$stage"
TMPDIR="$stage" workloads/level-3/operator-declarations/check.sh \
    "$stage/papers/examples/grammar-authoring"
```

Both readers must match 34 statements each. The two-file invocation passes
both paths to one CoD process. The final row of the second file ends at EOF.
The second invocation tests the grammar edit in `inherit.diff`. The additional
ten rows in `ties.input` exercise the earlier occurrence across a call and a
tighter operator, then an inner conflict, a nested miss and a successful call.
The outer conflict at 50 cites 30, distinct from the definition at 9.

The last four rows reuse argument levels and distinguish a right threshold
from the previous left operand. The expected first sites are 112 and 133.

## Grammar and candidate

[The current declaration](Reader.cod#L188-L208) uses the same
`decimal_then` as the [manifest](../transfer-manifest/InlineFrame.cod).
It turns off the digit hint and accepts the spelling before copying the
rank into the draft. A wrong `(rank:bool)` receiver is rejected at 196:111.

Read `statement` for publication and `line` for recovery. Each statement gets
a draft. A declaration can only change the visible prefix after its terminator
has succeeded. The expression entry consumes its own terminator. A binary node
retains both the operator span and its definition offset. The baseline needed a backwards scan
over tighter operators and balanced parentheses to report both sites on
ambiguity. Here `expression_line_sites` supplies the actual earlier span at
the point of failure. It clears the span at entry. The existing token and
diagnostics still describe the offending operator and legal continuations.

Compare the two `inherit.diff` files. Both add one rule, reuse the same
spelling parser and leave scanning, recovery and publication alone. The
candidate replaces the nested callback with a third alternative and a change
of import. It still needs explicit owners and a mutable row, and the new
three-way helper still performs two ordinary choices if both are reached.

`Reader.cod` contains the entire grammar. The part from `region Result` on
is the driver. It keeps the file, spelling bytes, fixity rows and trees in
one region. Run diagnostics are traced while live. Rows and trees are read
after the parse run closes, with the source revision still open. Failed
draft allocations remain until the file closes. Ranks fit UInt64 in this
experiment. The test-only traversal is recursive on shallow inputs.

`render.py` formats the numeric trace, taking spelling slices from the
original input. It normalizes the closing parenthesis label to the reference
literal, checks the order of registered diagnostics and accounts for published
rows. It does no parsing, operator selection or error recovery. See
[CoD v0.4.0 Parser](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md).
