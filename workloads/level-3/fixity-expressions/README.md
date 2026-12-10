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
