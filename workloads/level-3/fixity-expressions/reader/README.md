# A prebuilt cost reader

Run `./check.sh` in this directory on Linux with the checked compiler installed. It prepares a private copy of the cost workload. [CostGrammar.cod](CostGrammar.cod) and [CostAtom.cod](CostAtom.cod) replace the direct versions. Both reuse the original operator configuration, scanner, declaration parser, expression loop, constructors, recovery and observations. The extra [reader](ReadGraph.cod) decodes grammar data at run time. The script builds each executable once before changing any graphs.

Each [cost.graph](cost.graph) row is an operation byte, three operand bytes and LF. Index rows from zero using one decimal digit. A dash fills an unused operand. An operand must name an earlier row except at the two consuming sites that may reenter the last row. This is a restriction of this ten-row experiment. An unguarded cycle is invalid even if another branch would consume.

| Row | Result | Operation |
| --- | --- | --- |
| `N---` or `R---` | Name | Read an identifier under the supplied or restricted policy. |
| `M0--` | Expr | Map the span from Name row 0 to a Name expression. |
| `C015` | Expr | Read the same Name once. Use adapter 1 on absence of an opener. After consuming an opener, read arguments at entry 5. |
| `Q---` | Expr | Parse quoted text. |
| `G5--` | Expr | Consume an opener and group a child from entry 5. |
| `E342` or `S342` | Expr | Use quoted row 3, group 4 and named branch 2. |

The reader validates every operation and edge before it publishes the grammar. The name used by an optional call and the input to its adapter must be the same row. The quote and grouping operations are mandatory in this format. Their behavior is fixed in the reader. The named branch can select a conversion alone. The ordinary entry follows that branch through the checked rows on each name. The specialized entry uses the leaf and call decision saved during validation. Both keep the same table and allocate the same plan. No supplier, current parse state or output owner is saved in the plan.

[CheckReader](CheckReader.cod) emits 10 after preparation and before running actions. Its result encodes the outcomes for `x`, `f(x)` and `x_y`. The supplied plan gives 131. Replacing the last operand with 1 gives 121 because the call suffix now fails at byte 1. A second leaf without underscore support gives 132. The failure is committed, located and leaves no root. Each run uses new parse and result owners. The tree check occurs after parsing closes. A rejected graph fails the factory assertion before the marker. This fixture returns 0 for a failed precondition, including unreadable input. It provides no general grammar diagnostic.

The closed reader cannot install arbitrary user-defined operations or result types after compilation. Compare [the typed pair](../reusable-rule/PairChoice.cod), which accepts children with different layouts at specialization time and receives the two operations at the call. [CheckTermChoice](../CheckTermChoice.cod) sends both into one expression slot. See [CoD v0.4.0 parser design](https://github.com/e-wrks/cod-lang/blob/v0.4.0/design/ParserCombinatorLibSupport.md).

For measured execution run `STACK_KIB=512 REPEATS=3 ../depth.sh reader 8 64 1000 100000`. Both entries use the same executable, changing only the last operation byte between processes. See [the measurement boundaries](../README.md#depth-and-repeated-parsing). The grammar timer includes reading the graph, validation and plan construction. The parse timer excludes those steps. Neither measurement represents a general-purpose grammar interpreter.
