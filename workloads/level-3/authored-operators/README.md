# Authored infix operators

The numeric formula caller reads a vocabulary before parsing the formula file. Each vocabulary row gives associativity, rank, evaluation operation and spelling. The four files register the same spellings with different fixities. The evaluator visits the grouped AST and applies `decimal` as `10*a+b` and `multiply` as `a*b`.

The [Megaparsec reference](Reference.hs) uses 9.8.3 with `makeExprParser` from parser-combinators 1.3.0. Number and group terms are defined by the client. Symbolic tokens are complete contiguous runs in this grammar's ASCII alphabet. Lookup compares the complete spelling, and each operator occurrence in the tree carries the original byte span. Exact `//` and `::` are excluded from the operator vocabulary. The numeric fixture has no fraction production. The longer spellings `//+` and `::+` are single tokens. [CoD v0.3.0 symbolic tokens](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Source.md#symbolic-tokens-and-operations)

With the pinned packages available to GHC, set `stage` to a writable directory for temporary files and run from the repository root.

```sh
workload="$PWD/workloads/level-3/authored-operators"
ghc -Wall -Werror -package megaparsec -package parser-combinators \
    -outputdir "$stage/vocabulary-objects" -o "$stage/vocabulary" "$workload/Reference.hs"
for rules in left right nonassociative tight; do
    "$stage/vocabulary" "$workload/$rules.operators" "$workload/formulas.txt"
done
```

| Formula | Observation |
| --- | --- |
| `1 <+> 2 <+> 3` | `123` with left association, `33` with right association, or the second operator rejected at `[8,11)` with nonassociativity. The two occurrence spans are `[2,5)` and `[8,11)`. |
| `1 <+> 2 * 3` | `16` when `<+>` binds more loosely than `*`, `36` when it binds more tightly. |
| `1 <+> (2 <+> 3)` | `33` in all four vocabularies. The inner parentheses establish an independent expression. |
| `1 <+>> 2`, `1 //+ 2`, `1 ::+ 2`, `1 :: 2` | Complete unexpected tokens at `[44,48)`, `[53,56)`, `[61,64)` and `[69,71)`. Each expected set contains `<+>`, `*` and the label `end of formula`. |
| `1 <+> )` | The consumed operator requires a term. The diagnostic retains `)` at `[80,81)` and only the label `term`. |
| `4*5` | Recovery reaches the final formula at `[82,85)` and evaluates it to `20`. |
