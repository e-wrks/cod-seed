# Cost formula expressions

A declaration spells `cost name = expression`. Terms are names or parenthesized formulas. The host supplies the operator ranks and associativity at runtime. The parser uses the original bytes for half-open declaration and expression spans. A line break or EOF completes the declaration. An invalid declaration yields a diagnostic and recovery continues on the next line.

The [Haskell reference](Reference.hs) uses Megaparsec 9.8.3 and `makeExprParser` from parser-combinators 1.3.0. The author supplies the recursive term, maps the runtime table to `InfixL`, `InfixR` and `InfixN`, and wraps declarations in `withRecovery`. `makeExprParser` handles recursive operator binding, including the scope of the operator expectations shown by the closing delimiter.

With the pinned packages available to GHC, run the reference from the repository root. Set `stage` to a writable directory for generated files.

```sh
workload="$PWD/workloads/level-3/fixity-expressions"
ghc -Wall -Werror -package megaparsec -package parser-combinators \
    -outputdir "$stage/reference-objects" -o "$stage/reference" "$workload/Reference.hs"
"$stage/reference" "$workload/precedence.cost" "$workload/valid.cost" "$workload/recover.cost"
"$stage/reference" --flipped "$workload/precedence.cost"
```

| Input | Reference result |
| --- | --- |
| `a+b*c`, usual ranks | `+(a, *(b, c))` |
| Same source, ranks of `+` and `*` exchanged | `*(+(a, b), c)` |
| `(a+b)*c` | `*(group(+(a, b)), c)` |
| `a+b+c` | `+(+(a, b), c)` |
| `a^b^c` | `^(a, ^(b, c))` |
| `((x))` | `group(group(x))` |

In `recover.cost`, these are the original error offsets and structured items. The reference prints token bytes as decimal numbers. Recovery reaches `cost later = a*b+c` at `[55,73)` with tree `+(*(a, b), c)`.

| Offset | Unexpected | Expected tokens | Expected label |
| --- | --- | --- | --- |
| 16 | `<` | `*`, `+`, `^` | end of declaration |
| 36 | `)` | | term |
| 54 | LF | `*`, `+`, `<`, `^` | closing parenthesis |

## CoD comparison

The [CoD declaration](CostFile.cod) scans `cost name =` and calls `formula`. It publishes the completed tree only after `formula` accepts a line break or EOF. The authored [terms](Expressions.cod) use `match_chunk` for `(`, run the same expression rule recursively, and own the closing `)`. The working table in [the hosted caller](IndexedCosts.cod) changes `+` and `*` ranks without changing the input or expression rule. Both declarations and terms use the same indexed source. The run borrows an immutable grammar and writes nodes in the independent result owner.

The Haskell author supplies a term and the fixity table to `makeExprParser`. In CoD, one workload-local expression rule centralizes the precedence loop, associativity and available operator expectations. Its two terminator uses share the expectation merge, and declaration recovery uses public `pcl.with_recovery`. A second grammar needs a reusable public operation that accepts its own terms and operator spellings. This comparison covers the four configured one-byte spellings.

Use the [transfer manifest source-driver setup](../transfer-manifest/README.md) through `chmod +x "$stage/link"` to prepare the archive and linker wrapper. From the repository root run the checked booter with that same stage.

```sh
repo=$PWD
export PCL_WORKLOAD_CLANG="$repo/.deps/llvm/bin/clang"
cd workloads/level-3/fixity-expressions
CC="$stage/link" TMPDIR="$stage" "$repo/build/checked/bin/cod-booter" \
    --run IndexedCosts.cod "$stage/source-driver.a"
```

Expect four lines containing `1` for the normal ranks, flipped ranks, valid file and recovery file. Each result checks both 32-bit and 64-bit owner widths. The [observers](Observations.cod) compare all accepted tree shapes and spans after the run owner has closed. They check the three recovery diagnostics by byte, offset, label and exact expected token set while the run remains live. The recovered file publishes only the later declaration. The precedence file ends at EOF without a final line break.

The checked booter's standalone `--check-declarations` reports completion diagnostic 3 on the imported recovery callback in `CostFile.cod`. Hosted `--run` checks and executes that recovery path.
