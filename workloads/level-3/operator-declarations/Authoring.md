# Editing a grammar with public pcl

This assessment describes [16e6c8e](https://github.com/e-wrks/cod-seed/tree/16e6c8e/workloads/level-3/operator-declarations). The subsequent reader binds the rank with [decimal_then](Reader.cod#L196).

**The local edits got easier. General authoring parity with Megaparsec remains open.**
The expression loop now supplies both uses in a conflict and can apply different
comma policies inside a single expression. The cost and manifest authors can
change one label or move one branch without rewriting recovery. The largest
remaining difference is how to pass a parsed value to the next operation.
In the two counted productions the CoD author still writes two named
adapters, chooses where whitespace belongs and manages result slots.

This comparison uses the [reduced ASCII language][paper] and Megaparsec
9.8.3. The declarations change the **input file's** vocabulary. The tie rule
comes from [CoD v0.4.0, User-defined infix fixity][ties]. The CoD clients
use [v0.4.0, Parser][parser]. They use the checked booter at 18d11f6.
[119ffe1][base] preserves the initial client with the d1b01a6 library.
[Run the readers](README.md) with the paper files at eaa1ac6.

## A declaration and its next use

| Author's work | [Megaparsec source][hs] | [Original CoD][old] and [candidate](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod) |
| --- | --- | --- |
| Retain identity | [Token, Decl, Row and Expr][types] carry spellings, offsets and the selected declaration. | [Types and construction](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L18-L105) retain source spans, the definition offset on each binary and an ordered file of rows. Two cursors build a linked argument list. Each published call keeps its own chain. |
| Parse the head | [declaration][decl] binds `rank <- lexeme L.decimal` and `sym <- between (punct '(') (punct ')') symbol`. | [declaration and spelling](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L166-L212) use a local UInt64, a continuation for the decimal and three for the parenthesized run. Once the keyword matches, failure commits. |
| Select in source order | [source][source] runs `statement ops <* end` inside recovery. `Map.insert (spelling sym) d ops` applies only to an accepted definition. | [statement](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L237-L287) borrows `infix_table(file.bytes, file.rows, file.count)`. An expression finishes its line in the loop. A declaration checks LF or EOF before writing the new row and advancing the count. A repeat keeps the original site. |
| Parse a call | [named][climb] uses `optional` around the whole suffix. The opener commits to the remaining arguments and close. | [named](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L118-L132) makes just the opener optional. `open_call(step, name.past, false)` starts a strict list. [expression](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L142-L165) supplies three term actions and three argument actions, including construction of the final call. |
| Resolve ties | [climb and decide][climb] retain the earlier token with the recursive threshold. | The [baseline walk][walk] scans back over nested groups and tighter operators. [expression_line_sites][sites] gets the initiating span from the current operand or its direct child. The caller supplies a separate span and reads it on failure. |
| Recover | [rows][source] skips the failed line and recurs with the old map. | [line](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L270-L287) uses `with_line_recovery`. A rejected row records the error. Publication and the active vocabulary stay unchanged. |

For `a <=> f(b <=> c) ** d <=> e`, the last use at 50 conflicts with
30. The inner use at 38 and declaration at 9 have other roles. The [ten
controls](ties.expected) also reverse the direction clash after reusing a
level. The new entry clears the prior span, including on a later success.
Unknown uses still report the complete scanned token. Both CoD revisions
and the Haskell reader matched the ten rows.

### Add a spelling that reuses the original rank

| Change | Megaparsec | Baseline CoD | Candidate CoD |
| --- | --- | --- | --- |
| Prior choice | `declaration ops <\|> Parsed <$> expression ops` | Two suppliers to `ordered_choice` | Same |
| New branch | `<\|> inherit ops` | Nest `ordered_choice` for the last two suppliers | Select `choice_of_three` and insert `() => {{ inherit(table, input, run, issue, row) }}` |
| Complete new rule and surrounding edits | [Haskell patch][hpatch] | [Original patch][opatch] | [Candidate patch](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/inherit.diff) |

Each version adds one rule and changes one choice. The candidate also
changes the import. Both CoD versions reuse `spelling` and look up the
existing row. The rule writes a reuse draft or rejects the unknown
operator. The Haskell rule returns `Reuse sym old` or rejects. Scanners,
AST types, checkpoint, publication and recovery need no edits. No rank
is repeated. In [the edit input][edit], `operatorlater(a)` is a call,
junk fails at 77, and both later uses still select the definition at 25.
[compare.sh][compare] matched 28 rows across two files in one process
and six edit rows, before and after, for each implementation.

### Work outside the rule

* **Public library.** Relative to 119ffe1, [Expressions][loop] changed
  by 71 added and 18 removed lines, [Choice][choice] by 7 added,
  [ByteStream][count] by 19 added and 1 removed, and the [public
  entry][entry] by 7 added and 3 removed. These totals include declarations,
  compatibility wrappers, comments and spacing. The third alternative still
  uses two ordinary choices when both are reached.
* **Grammar.** The CoD file goes from 464 to 442 lines before the edit.
  The candidate has 17 import and spacing lines, 88 lines of types and
  construction and 182 lines of token, expression and statement code.
  Ten signatures from `named` through `read_file` state owner constraints.
  A fresh `ExpressionDrafts` belongs to each live expression. The Haskell
  file has 18 header lines, 14 lines of types and 89 lines from the source
  rule through token helpers. It implements its own precedence climb.
  Physical lines include whitespace. These boundaries describe where to
  read the code, without treating a line as a unit of effort.
* **Runner and output.** The remaining 155 CoD lines [own the result,
  read files, walk trees and emit observations](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/operator-declarations/Reader.cod#L288-L442).
  Input and index share one revision. Each file copies the bytes into
  the result region and reserves one fixity slot per indexed line. It emits
  diagnostics while the run lives and walks the results after it closes.
  [render.py](render.py) adds 69 observer lines, slices the original ASCII
  input and translates the closing label to the reference literal.
  Haskell's [last 38 lines][output] format rows and drive files.
  These are shallow tree printers. The rank comparison covers small
  nonnegative values, with UInt64 in CoD and Integer in Haskell.
* **Type feedback.** Replacing `ResultSlot[Expr]` with `ResultSlot[Row]`
  at the output in `parsed` fails at the call on line 221 with operand
  code 2. Replacing `maybe (Name name) id suffix` with `maybe name id suffix`
  in the reference reports expected Expr and actual Token at 83:21.
  Both reject the wrong result. Only GHC identifies both types here.

The local rank was a compiler workaround. In the [baseline][old],
remove `val rank <- 0:UInt64` and `row.rank <- rank` from `declaration`,
pass `row.rank` as the decimal output in the continuation and build the
before reader as in [check.sh](check.sh). On 18d11f6 the resulting
executable faults on the single line `infixl 6 (<+>)`. The [loan regression](../fixity-expressions/check-loans.sh)
now checks the original reader and both direct field variants, with and
without the continuation. The edited grammar must still pass all 34
observations. Overflow must leave the destination and its neighbours
unchanged.

## Other edits on the same public library

| Edit | Megaparsec | CoD baseline and change |
| --- | --- | --- |
| Recursive lists | [One production and import][lists] choose `sepBy` or `sepEndBy`. | Originally the loop required a term after each comma. The [library change][policy] keeps a flag per live argument list. The [paired edit][lists] changes one named opener and imports. Names starting with `s` stay strict even within a permissive parent. |
| Dependent bytes | [limitedDecimal and counted][limits] bind a size, run a separator and pass the size to `count`. | The [old local helper][local] moves to [counted_line_bytes][count]. Two named adapters supply limits 3 and 65535, labels and separators. A frame also consumes its bracket. Both callers lend a span and a covering line index. The count stays private to the helper. |
| Add and reorder copy | [One rule and one alternative][copy], then [swap two alternatives][swap]. | [Baseline][oldcopy] nests two suppliers. [Candidate][copy] uses the same three-way choice as the operator edit. One keyword helper import, one new rule and one choice change. Both set the selected kind explicitly, reuse the alias draft and keep line acceptance and publication unchanged. Compare [old order change][oldswap] and [new][swap]. |
| Tooling recovery | [Shared label and guard][label] supply a `Label` in the singleton test. | [NamedTerm][name] and [Tooling][tooling] previously repeated a literal. [Both implementations][label] introduce one shared definition and replace two uses. CoD also imports it. The next edit changes only that definition per grammar. |
| Runtime associativity | The [formula parser][formula] builds its table from the selected rows. | The [same CoD production][numeric] handles [left][left] and [right][right]. Only one word in the operator input changes. `1 <+> 2 <+> 3` gives 123 with root 8..11 or 33 with root 2..5. |

The [manifest script][manifest] keeps full diffs, imports, driver and
expectations. Both readers retain alias fallback until the opening
bracket. Failure after the bracket commits. Each path matches 15 rows
after extracting the rule and 21 with copy in each order. The first
version missed whitespace after a note length. The [extra eight rows][extra]
exercise every step. A bad adjacent byte at 32 expects both a digit
continuation and a colon. After a space, only colon remains at 43. A
space after the colon is payload. The helper preserves prior output on
failure. A nested separator supplier in a continuation reached a native
lowering limit and passing a projected draft directly hit an owner check.
The two named adapters count as author work. The helper handles indexed
line payloads only.

[Change term to operand][terms] exercises both policies. A stale guard
removes exactly three missing initializers. The strict parser still
reports eight errors over the three inputs. Correct tooling inserts two
zero-width children at 11 and 22 before the return at 23..45, plus one
at EOF in the other file. Started expressions skip the failed declaration.
[CheckPublicExit][exit] also enters a fresh parse during each binary
action and observes the outer exit unchanged. The ordinary and typed
entries both give 1.

## Verification boundaries

The loop initializes the new `ExpressionStep.trailing_comma` field to
false on each atom. Existing callbacks writing only `call` and
`name_past` remain strict. A client constructing the public record
directly must supply the additional field.

The [list trial][trial] matched 19 rows per policy, including spans,
expected labels and recovery. Strict published 3 and mixed published 9.
To repeat with the delivered library use the [archived directory](README.md)
from the repository root. The library patch is already included.

```sh
controls="$stage/papers/examples/grammar-authoring"
sed -e 's/^base=.*/base=b2e04bf/' -e '/^patch .*library.diff/d' \
    "$controls/lists.sh" > "$controls/current-lists.sh"
TMPDIR="$stage" bash "$controls/current-lists.sh" "$PWD"
```

The original 25 cost, 36 numeric and 20 manifest observations still hold.
[Pending growth][pending] and [labelled refusal][refusal] exercise
departures separately.

Run `STACK_KIB=512 bash workloads/level-3/fixity-expressions/depth.sh current 8 100000`.
The sampled native span was 64,496 bytes for both sizes on all six
shapes. This covers the typed cost loop with bounded hooks. The two
region columns are used bytes at 100,000, including retained allocations.

| Shape | Parse region | Result region |
| --- | ---: | ---: |
| Calls | 28,800,552 | 12,000,160 |
| Groups | 9,600,528 | 4,800,160 |
| Siblings | 32,000,840 | 6,400,280 |
| Left chain | 22,400,504 | 9,600,192 |
| Powers | 20,000,528 | 12,800,160 |
| Missing close and recovery | 28,801,152 | 12,000,176 |

The failed call leaves about 12 MB in the result region even though
only the subsequent declaration survives. The native measurement is a
sample, and the region totals include more than pending frames. This
run does not compare speeds. The [prior resource comparison][resource]
found lower Megaparsec median times on all six shapes at 1,000. Optimized
comparison awaits cfe. The open questions for authors are how to pass
dependent results with less explicit staging and how to make longer
choices as local as the three-way case.

[paper]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/AuthoringComposableParsers.md#a-small-language-for-the-comparison
[ties]: https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#user-defined-infix-fixity
[parser]: https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md
[base]: https://github.com/e-wrks/cod-seed/tree/119ffe1/workloads/level-3/operator-declarations
[hs]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs
[old]: https://github.com/e-wrks/cod-seed/blob/119ffe1/workloads/level-3/operator-declarations/Reader.cod
[types]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs#L19-L31
[decl]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs#L46-L56
[source]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs#L33-L44
[climb]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs#L59-L95
[walk]: https://github.com/e-wrks/cod-seed/blob/119ffe1/workloads/level-3/operator-declarations/Reader.cod#L214-L240
[sites]: ../../../booter/library/pcl/Expressions.cod#L636-L673
[hpatch]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/inherit.diff
[opatch]: https://github.com/e-wrks/cod-seed/blob/119ffe1/workloads/level-3/operator-declarations/inherit.diff
[edit]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/edit.input
[compare]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/compare.sh
[loop]: ../../../booter/library/pcl/Expressions.cod
[choice]: ../../../booter/library/pcl/Choice.cod#L260-L266
[count]: ../../../booter/library/pcl/ByteStream.cod#L287
[entry]: ../../../booter/library/pcl/__modu__.cod
[output]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/Operators.hs#L122-L159
[lists]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/grammar.diff
[policy]: https://github.com/e-wrks/cod-seed/commit/92c6484
[limits]: ../transfer-manifest/authoring/limits.diff
[local]: ../transfer-manifest/authoring/baseline-limits.diff
[copy]: ../transfer-manifest/authoring/copy.diff
[swap]: ../transfer-manifest/authoring/reorder.diff
[oldcopy]: ../transfer-manifest/authoring/baseline-copy.diff
[oldswap]: ../transfer-manifest/authoring/baseline-reorder.diff
[label]: https://github.com/e-wrks/cod-seed/commit/b2e04bf
[name]: ../fixity-expressions/NamedTerm.cod
[tooling]: ../fixity-expressions/Tooling.cod
[formula]: ../authored-operators/Reference.hs
[numeric]: ../authored-operators/NumericTerms.cod#L109-L127
[left]: ../authored-operators/left.operators
[right]: ../authored-operators/right.operators
[manifest]: ../transfer-manifest/authoring/README.md
[extra]: ../transfer-manifest/authoring/trivia.manifest
[terms]: ../fixity-expressions/check-terms.sh
[exit]: ../authored-operators/CheckPublicExit.cod
[trial]: https://github.com/e-wrks/cod-effects/blob/eaa1ac6403e6e6000013d7d247849b2d96c3e4e0/papers/examples/grammar-authoring/lists.sh
[pending]: ../fixity-expressions/CheckPending.cod
[refusal]: ../fixity-expressions/reusable-rule/CheckLabelledRefusal.cod
[resource]: https://github.com/e-wrks/cod-effects/blob/5f90527298f2a0da0587c7f29644d5d1abba643a/papers/CostOfComposableParsing.md
