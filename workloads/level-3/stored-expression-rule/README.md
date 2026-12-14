# Stored expression rule

This source is the concrete caller for the stored-rule review. A command publishes the expression rule and opens it readonly. It parses `x` and `((x))` with separate sessions and AST owners, releases the first AST, and reads the second tree. [Stored-rule review](https://github.com/e-wrks/cod-lang/issues/6)

The driver expects `101 105 202 400 300 41` at each pointer width. The first two outcomes are consumed successes with spans checked against each expression. The missing closing delimiter produces consumed failure at byte 2. An unbound spelling fails without consuming input. The EOF recovery callback checks that it receives the exact root published by the adapter, a missing-expression node with a zero-width span at EOF. The success callback that returns 41 leaves the original call, after which the driver checks that one callback ran and one cleanup completed.

Run `cod-booter --run /path/to/stored-expression-rule/__main__.cod` from a fresh directory for the generated grammar images. The booter prints the six stored-rule observations at 32 and 64 bits, followed by `101 111 202` at both widths for ordered choice.

Ordered choice reopens a grammar with an `x` rule and a `y` rule. Input `x` succeeds on the left and produces `101`. Input `y` reaches the right rule at the original cursor after an empty failure and produces `111`. Input `((y))` commits the left failure at byte 2 with expected token `x` and produces `202`. The caller verifies that each parse delivers one outer outcome and that only `y` enters the right rule.

The rule borrows its grammar from readonly `G`. Each call supplies a fresh parse session and the writable owner for its output nodes. The synchronous callbacks borrow the offered node and session records from their respective owners and run in the original supplier’s activation. The workload imports session and choice operations through the top-level `pcl` namespace. For a future composition that needs child rules with different layouts or a caller-selected callback result type, take the first written operation and its expected result to design. [Bundled entry](../../../booter/library/pcl/__modu__.cod) · [Rule implementation](ExpressionRule.cod) · [Caller](./__main__.cod) · [Design review criteria](https://github.com/e-wrks/cod-lang/blob/4977a266d5973aebff55fe274be5ee9df45d30c4/design/ParserCombinatorLibSupport.md#linked-result-for-one-stored-expression-rule)

## Terminal delivery

The rule uses [explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/c4f6aaf/spec/ResultsAndCleanup.md#explicit-tail-transfer)
for consumed success, consumed failure and empty failure. The adapter
waits for the empty-failure callback to finish before publishing a missing
node and transferring to empty success. This keeps the fallback flag in
the live adapter. Ordered choice still waits for the left attempt before
deciding whether to restore the cursor and enter the right rule.
