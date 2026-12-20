# A declaration changes the next expression

[Run the two CoD readers](../../README.md#writing-a-grammar-with-pcl) with `bash workloads/pcl.sh`. Read the [input](../parser-backtracking/damaged.input) in order. Only successful declarations change the vocabulary available to the next line.

```cod
with_line_recovery(input, lines, run, issue) {{
    statement(file, input, lines, run, issue, row)
}};
```

[Statement](Reader.cod#L215-L248) tries a declaration and an expression. The declaration writes a fixity and advances `run.state.visible` before checking the end of the line. On line two the trailing junk invalidates that provisional definition. [Recovery](Reader.cod#L250-L269) restores the prior visible prefix, records the error at 27 and skips the line. No explicit undo appears in the grammar. The next `**` is unknown, `+` still works and a later clean declaration of `**` succeeds.

[Expression construction](Reader.cod#L115-L137) supplies the application's tree and list operations to the library. Compare the arguments in the final `f(x + y ** z, (x + y) ** z)`. The second group changes which operator is at the root. [Report](Reader.cod#L379-L404) reads those results after parser scratch closes.

[After a name](Reader.cod#L96-L105), `optional_token("(")` reads just the opener. An absent opener leaves the cursor alone and lets the grammar deliver a name. Each [open call](Reader.cod#L66-L69) starts an empty list in the result region. [Append](Reader.cod#L37-L44) keeps the tail for constant-time insertion. When the close arrives, [the call](Reader.cod#L46-L50) keeps a readonly reference to that same list. Opening another call at the same depth leaves the earlier list intact.

[Keep missing arguments](missing/) compares this strict reader with the grammar-supplied recovery node, independent trailing-comma policy and the diagnostics retained after retry.

## Names and operators

The [Unicode input](unicode.input) starts with `infixr 9 ( ·+ )`.
[One installation](Reader.cod#L392-L397) supplies the file. The grammar
extends CoD's `symbol` predicate by `?` to keep the earlier formula
vocabulary. The [consuming rule](Reader.cod#L139-L153) reads
`lexeme(symbol, "operator")`. It gets [11,14) and the space takes the
cursor to 15. Only a successful close lets the caller write the span
and rank. The [expression probe](Reader.cod#L107-L113) applies that
same predicate up to the current line's byte limit without touching
the session. Both see the full spelling, even when only `·` is known.
The [rendered trees](unicode.expected) show the right and left groups,
a missing close, rollback on trailing junk and a later good definition.

Use `lexeme(initial, following, "term")` for the ordinary name rule.
The standalone `infixl` still parses as a name. `while变量` is one
identifier and the two spellings of é have different byte lengths.
[Source and parser checks](../../level-2/unicode-profile) exercise the
shared [v0.6.0 rules](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/libraries/Parser.md#rune-predicates-and-lexemes).

The complete reader has 389 nonblank lines, down from 412 at [34726db](https://github.com/e-wrks/cod-seed/tree/34726db/workloads/level-3/operator-declarations).
Imports take 18, node and row setup 61, tokens and productions 112,
statement handling and recovery 52, result storage and tracing 100,
and the driver 46. These counts include the local rejection handlers, bounded
probe and rank callback. The [optional literal](../../../booter/library/pcl/Parsing.cod#L149-L159) adds nine lines of CoD, one import line and two comment lines to the library. The [renderer](render.py) slices the original
bytes before decoding each spelling. The visible prefix is a
[GrammarMark](../parser-backtracking) for one append-only table.
Unrelated writes, allocations and I/O do not roll back.

<details>
<summary>Independent controls, historical edits and adapters</summary>

The current regression and short review use the checked-in declaration spelling. For the earlier caller use the [pre-migration revision](https://github.com/e-wrks/cod-seed/tree/9656f0d/workloads/level-3/operator-declarations).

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

[The current declaration](Reader.cod#L169-L188) uses the same
`decimal_then` as the [manifest](../transfer-manifest/InlineFrame.cod).
It turns off the digit hint and accepts the spelling before copying the
rank into the draft. A wrong `(rank:bool)` receiver is rejected at 176:111.

Read `statement` for publication and `read_row` for recovery. Each statement gets
a draft. A failed terminator rolls back the provisional visible prefix. The expression entry consumes its own terminator. A binary node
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

</details>
