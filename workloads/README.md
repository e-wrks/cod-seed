# Compiler-validation workloads

| Level | What it exercises |
| --- | --- |
| [1](level-1/) | Focused language operations and small module examples. |
| [2](level-2/) | Compiler storage and native-provider interfaces, with their C observers and companion modules. |
| [3](level-3/) | Multi-module application scenarios such as audit entry construction, sheet dispatch, startup effects and parsing a saved expression rule. |

An observer or helper stays with the source it serves. A hosted command starts at its entry module. Some component workloads expose functions or C providers and are exercised by their associated caller.

Run [the borrowed member result](level-2/borrowed-member-result/__main__.cod) with `--run`. [Snapshot](level-2/borrowed-member-result/Snapshot.cod) imports [Session](level-2/borrowed-member-result/Session.cod) and extends it. Selecting the same method directly and through [a rename](level-2/borrowed-member-result/Reports.cod) gives one method. The bare function and [a client with its own selected extension](level-2/borrowed-member-result/Alternate.cod) each return 99. A [base-only client](level-2/borrowed-member-result/BaseOnly.cod) uses dotted syntax for its local free function and reads 8 and 91 from the two arguments. [Mixing owners in that call](level-2/borrowed-member-result/OtherArgument.cod) must fail at `other.issue`. The snapshot method saves 41 in the receiver’s region. After a backing move, the saved value still reads 41 directly and through a helper. `bundle.visit()` reads the updated 42 exactly once. Expect `41` at both widths, then `77` twice when only the roots fit and the visitor stays uncalled.

[Selecting both extensions](level-2/borrowed-member-result/Conflict.cod) in one module must identify both definitions even without a call. A [using-only client](level-2/borrowed-member-result/UsingOnly.cod) cannot define a new method. Check that [a different run](level-2/borrowed-member-result/OtherRun.cod), [missing allocation authority](level-2/borrowed-member-result/NoAuthority.cod), [a write through the readonly result](level-2/borrowed-member-result/Readonly.cod) and [a write through the visitor’s readonly loan](level-2/borrowed-member-result/ReadonlyOffer.cod) all fail. See [CoD visibility and family identity](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#visibility-and-family-identity) and [named dotted calls](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#named-dotted-calls).

Run [the imported Rune result](level-2/rune-result/__main__.cod) with `--run` at either pointer width. Expect `9`, `13` and `41` for the two empty arms and a four-byte rocket starting at byte 37. This isolates the independent sum returned by an ordinary function before the [operator scanner](level-3/authored-operators/README.md#utf-8-operator-comparison) reads actual UTF-8. [An integer field initializer](level-2/rune-result/IntegerField.cod) and [a procedure call inside the producer](level-2/rune-result/ImpureResult.cod) must both be rejected. [CoD result rules](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/ResultsAndCleanup.md#structural-results-and-receiving-lists)

Run `bash workloads/level-2/booter-cli/check.sh build/checked/bin/cod-booter` to check option parsing and hosted argument forwarding through the normal booter entry point.

The [conditional loop control](level-2/booter-cli/conditional-loop/Control.cod) exercises short-circuit tests, local transfers, cleanup, generator feedback and a million iterations. Run `bash workloads/level-2/booter-cli/conditional-loop/check.sh build/checked/bin/cod-booter` for both widths and the rejected transfers. The [hosted entry](level-2/booter-cli/conditional-loop/__main__.cod) prints `41` and `134234`. The second trace checks that a case resumes at the next arm after an inner loop exits and a finalizer runs.

For the seed, translate [Seed.cod](level-2/booter-cli/conditional-loop/Seed.cod) and the [two-cursor text prefix check](level-2/booter-cli/seed-view/Prefix.cod) separately with `cod-seed --translate`, `--emit-llvm` and `--emit-c-provider`. Link each result and its generated provider with the [C observer](level-2/booter-cli/conditional-loop/observe.c) and `libcod-runtime.a`. Each prints `41` at either pointer width. [Conditional loops](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Iteration.md#conditional-loops)

The [lexical-record reader workload](level-2/booter-cli/CheckViewSyntax.cod) checks owner order, component qualifiers, labelled returns, cursor bindings and receiver syntax at both owner widths. Run it with `cod-booter --run`. It prints `1` four times.

Run `bash workloads/level-2/booter-cli/check-view-declarations.sh build/bin/cod-booter` to check nominal view declarations, labelled results, cursor field access and the named String iterator declaration.

Develop the parser-combinator library in this repository, starting from the [stored expression rule](level-3/stored-expression-rule/README.md). The production compiler will build on the workload after its library behavior has been exercised here.
