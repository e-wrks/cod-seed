# Compiler-validation workloads

| Level | What it exercises |
| --- | --- |
| [1](level-1/) | Focused language operations and small module examples. |
| [2](level-2/) | Compiler storage and native-provider interfaces, with their C observers and companion modules. |
| [3](level-3/) | Multi-module application scenarios such as audit entry construction, sheet dispatch, startup effects and parsing a saved expression rule. |

An observer or helper stays with the source it serves. A hosted command starts at its entry module. Some component workloads expose functions or C providers and are exercised by their associated caller.

Run `bash workloads/level-2/booter-cli/check.sh build/checked/bin/cod-booter` to check option parsing and hosted argument forwarding through the normal booter entry point.

The [lexical-record reader workload](level-2/booter-cli/CheckViewSyntax.cod) checks owner order, component qualifiers, labelled returns, cursor bindings and receiver syntax at both owner widths. Run it with `cod-booter --run`. It prints `1` four times.

Run `bash workloads/level-2/booter-cli/check-view-declarations.sh build/bin/cod-booter` to check nominal view declarations and labelled factory results, including value types, loan owners, access and nullable components.

Develop the parser-combinator library in this repository, starting from the [stored expression rule](level-3/stored-expression-rule/README.md). The production compiler will build on the workload after its library behavior has been exercised here.
