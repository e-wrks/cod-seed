# A declaration changes the next expression

This ordinary public pcl client reads the [reduced input language](https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/AuthoringComposableParsers.md#a-small-language-for-the-comparison).
The baseline uses the expression loop from d1b01a6 and the checked compiler at
18d11f6. Use the root build and selfcheck, GHC with Megaparsec 9.8.3, Python 3,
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
six rows in `ties.input` exercise the earlier occurrence across a call and a
tighter operator, then an inner conflict, a nested miss and a successful call.
The outer conflict at 50 cites 30, distinct from the definition at 9.

## Baseline

Read `statement` for publication and `line` for recovery. Each statement gets
a draft. A declaration can only change the visible prefix after its terminator
has succeeded. The expression entry consumes its own terminator. A binary node
retains both the operator span and its definition offset. This alphabet has
no quoting, so the extra backwards walk on an ambiguous use can skip balanced
parentheses and tighter operators. It is application code needed to recover
the earlier occurrence missing from the loop's error.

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
