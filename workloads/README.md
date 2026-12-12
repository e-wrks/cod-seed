# Compiler-validation workloads

| Level | What it exercises |
| --- | --- |
| [1](level-1/) | Focused language operations and small module examples. |
| [2](level-2/) | Compiler storage and native-provider interfaces, with their C observers and companion modules. |
| [3](level-3/) | Multi-module application scenarios such as audit entry construction, sheet dispatch, startup effects and parsing a saved expression rule. |

An observer or helper stays with the source it serves. A hosted command starts at its entry module. Some component workloads expose functions or C providers and are exercised by their associated caller.

Run [the imported Rune result](level-2/rune-result/__main__.cod) with `--run` at either pointer width. Expect `9`, `13` and `41` for the two empty arms and a four-byte rocket starting at byte 37. This isolates the independent sum returned by an ordinary function before the [operator scanner](level-3/authored-operators/README.md#utf-8-operator-comparison) reads actual UTF-8. [An integer field initializer](level-2/rune-result/IntegerField.cod) and [a procedure call inside the producer](level-2/rune-result/ImpureResult.cod) must both be rejected. [CoD result rules](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/ResultsAndCleanup.md#structural-results-and-receiving-lists)

Run `bash workloads/level-2/booter-cli/check.sh build/checked/bin/cod-booter` to check option parsing and hosted argument forwarding through the normal booter entry point.

The [lexical-record reader workload](level-2/booter-cli/CheckViewSyntax.cod) checks owner order, component qualifiers, labelled returns, cursor bindings and receiver syntax at both owner widths. Run it with `cod-booter --run`. It prints `1` four times.

Run `bash workloads/level-2/booter-cli/check-view-declarations.sh build/bin/cod-booter` to check nominal view declarations, labelled results, cursor field access and the named String iterator declaration.

Develop the parser-combinator library in this repository, starting from the [stored expression rule](level-3/stored-expression-rule/README.md). The production compiler will build on the workload after its library behavior has been exercised here.
