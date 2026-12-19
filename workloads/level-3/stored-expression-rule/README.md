# Stored expression rule

This source is the concrete caller for the stored-rule review. A command publishes the expression rule and opens it readonly. It parses `x` and `((x))` with separate sessions and AST owners, releases the first AST, and reads the second tree. [Stored-rule review](https://github.com/e-wrks/cod-lang/issues/6)

The driver expects `101 105 202 400 300 41` at each pointer width. The first two outcomes are consumed successes with spans checked against each expression. The missing closing delimiter produces consumed failure at byte 2. An unbound spelling fails without consuming input. The EOF recovery callback checks that it receives the exact root published by the adapter, a missing-expression node with a zero-width span at EOF. The success callback that returns 41 leaves the original call, after which the driver checks that one callback ran and one cleanup completed.

Use the [private library stage](../parser-backtracking). Run its `cod-booter --run /path/to/stored-expression-rule/__main__.cod` from a fresh directory for the generated grammar images. The booter prints the six stored-rule observations at 32 and 64 bits, followed by `101 111 115` at both widths for ordered choice.

Ordered choice reopens a grammar with an `x` rule and a `y` rule. Input `x` succeeds on the left and produces `101`. Input `y` reaches the right rule at the original cursor after an empty failure and produces `111`. Input `((y))` rejects the left rule at byte 2, restores entry and produces `115` through the right rule. Each parse delivers one outer outcome.

The rule borrows its grammar from readonly `G`. Each call supplies a fresh parse session and the writable owner for its output nodes. The synchronous callbacks borrow the offered node and session records from their respective owners and run in the original supplier’s activation. The workload imports session and choice operations through the top-level `pcl` namespace. For a future composition that needs child rules with different layouts or a caller-selected callback result type, take the first written operation and its expected result to design. [Bundled entry](../../../booter/library/pcl/__modu__.cod) · [Rule implementation](ExpressionRule.cod) · [Caller](./__main__.cod) · [Design review criteria](https://github.com/e-wrks/cod-lang/blob/4977a266d5973aebff55fe274be5ee9df45d30c4/design/ParserCombinatorLibSupport.md#linked-result-for-one-stored-expression-rule)

## Terminal delivery

The rule uses [explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/c4f6aaf/spec/ResultsAndCleanup.md#explicit-tail-transfer)
for consumed success, consumed failure and empty failure. The adapter
waits for the empty-failure callback to finish before publishing a missing
node and transferring to empty success. This keeps the fallback flag in
the live adapter. Ordered choice still waits for the left attempt before
deciding whether to restore the cursor and enter the right rule.

## Pending calls and operators

[Depth](Depth.cod) exercises [tail transfer between productions](https://github.com/e-wrks/cod-lang/blob/c4f6aaf/design/ParserCombinatorLibSupport.md#tail-transfer-between-productions)
using a small expression grammar and a real ParseSession. A pending call
must still consume a close and create its parent. A pending operator
must combine two children. The parser transfers between descent and
resumption and forwards the same synchronous callback. Only the stack
of frames in the run grows with the unfinished work. No frame holds a
callback or a pointer into the output owner.

Each input byte reserves room for one three-word frame and one five-word
node in separate owners. The counts below exclude array headers and
allocation overhead. The successful callback checks peak depth, node
count and root. The caller checks the construction order, child indices
and byte spans after releasing the run. In the mixed expression, addition
groups to the left and exponentiation groups to the right.

| Input | Capacity of each array | Peak pending | Nodes completed | Stack samples |
| --- | ---: | ---: | ---: | ---: |
| `f(g(x))+a+b^c^d` | 15 | 3 | 11 | 19 |
| 8 nested calls | 25 | 8 | 9 | 19 |
| 100,000 nested calls | 300,001 | 100,000 | 100,001 | 200,003 |
| 8 powers | 17 | 8 | 17 | 27 |
| 100,000 powers | 200,001 | 100,000 | 200,001 | 300,003 |

The last two runs omit the outer close after 8 and 100,000 nested calls.
The first declaration publishes no root. The ordinary `with_line_recovery`
path saves one diagnostic at the line feed, byte 26 or 300,002. The
second declaration `b=y(z)` reuses the arrays and publishes two nodes.
The diagnostic survives reuse of the working header. There are 23 and
200,007 samples respectively, including both attempts.

Use a private output directory in `stage`. The [observer](../../level-2/tail-transfer/observe.c)
samples the native stack at zero markers in both productions and the
callback. Each of the seven results should be 41. Compare the spans
within each pair of depths. This measures this grammar alone. The
general pcl precedence climb still recurses.

```sh
src=workloads/level-3/stored-expression-rule/Depth.cod
build/checked/bin/cod-booter --check-declarations "$src"
build/checked/bin/cod-booter "$src" "$stage/parser.o"
.deps/llvm/bin/clang -O1 "$stage/parser.o" workloads/level-2/tail-transfer/observe.c \
    -Wl,--wrap=printf build/lib/libcod-runtime.a -o "$stage/parser"
(ulimit -s 512 && "$stage/parser")
```
