# Compiler-validation workloads

| Level | What it exercises |
| --- | --- |
| [1](level-1/) | Focused language operations and small module examples. |
| [2](level-2/) | Compiler storage and native-provider interfaces, with their C observers and companion modules. |
| [3](level-3/) | Multi-module application scenarios such as audit entry construction, sheet dispatch, startup effects and writing a grammar. |

An observer or helper stays with the source it serves. A hosted command starts at its entry module. Some component workloads expose functions or C providers and are exercised by their associated caller.

## Writing a grammar with `pcl`

From the repository root after [bootstrap and selfcheck](../README.md#build-on-linux-x86-64), run both examples with one command.

```bash
bash workloads/pcl.sh
```

Use the regular build, Python 3 and GNU patch. The [runner](pcl.sh)
checks every published row before displaying it. Pass a build directory
and optionally the path to its checked successor to use a staged build.
Both readers run directly against the build’s bundled library. The infix
manifest uses [Monad and Alternative](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#capabilities-for-composition).
For ordinary Boolean short-circuiting use [either and both](level-2/cap-operations#selecting-the-infix-operations).
The [previous staged reader](https://github.com/e-wrks/cod-seed/tree/ca2269d679401abfe8ff8fd4bc40800d2060ae88/workloads/level-3/parser-authoring)
remains pinned with its matching library. The earlier
[private review](https://github.com/e-wrks/cod-seed/blob/5d26a7b6a18ef4f497704210e0b4c5c9f6ff945f/workloads/pcl.sh)
remains available at its matching revision.

### Change a manifest grammar

[Read the rules and factory](level-3/parser-authoring/Regular.cod#L10-L75) alongside [seven lines of input](level-3/parser-authoring/frames.manifest). The length selects how many **bytes** to read. The empty test maps the result without retrying a successful false.

```cod
action note = (readNote >>= message) <&> isEmpty
action frame = (frameLength >>= payload) <&> isEmpty
action rule = note <|> frame <|> readReference <|> readCopy <|> readRoute
plan = make Plan in g { read = rule }
```

* [Add copy](level-3/parser-authoring/edits/copy.diff) with one owned callable and a place in the choice (+6/−1 nonblank lines). The error at byte 90 becomes `spare -> first`.
* [Try the reference first](level-3/parser-authoring/edits/reverse.diff) by exchanging two operands on one line. Both rules can try the shared `frame` prefix. After `[` or `=`, [`cut()`](level-3/parser-authoring/Regular.cod#L28-L50) keeps a malformed frame in the recognized rule, even across `>>=`.
* [Lower the maximum](level-3/parser-authoring/edits/small.diff) with `prepare_grammar(3)`. The four-byte frame now fails at byte 14 with `payload length exceeds 3 bytes`. The reference, empty payload and three-byte `界` still succeed.
* [Reuse the plan](level-3/parser-authoring/Regular.cod#L174-L198) from the delivered grammar owner. Each run has its own scratch and result. The reader [publishes the whole draft](level-3/parser-authoring/Regular.cod#L85-L95) with `root <- scratch` only after `end_line()` succeeds. A short body leaves the last published value alone. After scratch closes the caller can still read the result and its source.

### Learn operators while reading

[Follow one file](level-3/parser-backtracking/damaged.input) through [statement choice and recovery](level-3/operator-declarations/Reader.cod#L215-L269). The malformed definition of `**` leaves `+` available. The next use of `**` fails. A later valid declaration makes `x ** y ** z` group to the right. After the bad list `f(x,)`, the reader accepts `ok()` and prints a two-argument call. Compare `x + y ** z` with `(x + y) ** z` in that final tree. The [tree walk](level-3/operator-declarations/Reader.cod#L379-L404) runs after the session closes.

[Learn a Unicode spelling](level-3/operator-declarations/unicode.input) with the [same predicates](level-3/operator-declarations/Reader.cod#L93-L145) for reading names and declaring operators. The [expected rows](level-3/operator-declarations/unicode.expected) give the exact byte range of each use and the declaration it selects.

After a [name](level-3/operator-declarations/Reader.cod#L96-L105), `optional_token("(")` distinguishes a call from a bare name. Each completed call keeps [its own list](level-3/operator-declarations/Reader.cod#L37-L50), so later siblings can start fresh.

[Keep omitted arguments](level-3/operator-declarations/missing/) with one additional branch in the expression builder. The strict grammar drops `f(a,,g(x,y),,z)` at byte 4. The tolerant version keeps all five positions, reports missing terms at 4 and 12 and continues to `ok()`. The tree remains invalid. Allowing a trailing comma is a separate choice.

**Further checks.** [Transfer and graph identity](level-2/product-transfer) · [Unicode profile](level-2/unicode-profile) · [Manifest costs and limits](level-3/parser-authoring#boundaries-and-costs) · [Operator construction](level-3/operator-declarations) · [Backtracking, diagnostics and independent comparisons](level-3/parser-backtracking) · [Earlier workload index](https://github.com/e-wrks/cod-seed/blob/3b3d3a78dd1661558f9177a6223914d532fe2d3d/workloads/README.md#writing-a-grammar-with-pcl)

## Other compiler checks

The [stock label factory](level-2/keyed-factory/README.md) checks structural owner requirements and follows the chosen manager and key operations through growth and forwarding.

The [conversion checks](level-2/explicit-conversions/README.md) compare the seed and both booters on enum codes, typed numeric pairs, direct rounding and cleanup on an inexact conversion. The [enum boundary checks](level-2/ordering-enum/README.md#native-calls-and-entries) link the same callers against C providers and test invalid inputs and replies before publication.

The [private compiler profile](level-3/private-profile/README.md) assembles the checked implementation from a pinned archive and private patches. The [native bind checks](level-3/native-bind/README.md) run the unedited mixed view, value and loan clients. Its other controls cover [member identity](level-3/member-origin/Quote.cod), the [selected counter](level-3/bind-loan/PickBind.cod) and [parser fallback](level-3/shared-bind/Reader.cod). The [historical index](https://github.com/e-wrks/cod-seed/blob/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/README.md) links the earlier comparisons and their replay instructions.

The [generic declaration migration](level-3/generic-declaration-migration/README.md) builds both readers and their matching libraries in a private archive. It checks `∀[T]` and `forall [T]` on declarations and retains `where [UInt64]` on calls.

The [call-clause checks](level-2/call-clauses/README.md) cover type literals, competing candidates, the 230-cent price card and lexical placement through cleanup.

The [dotted selection checks](level-2/dotted-selection/README.md) distinguish a member, a free function selected by the caller and a public function in the type's defining module. They also cover grouped path receivers, field accessors and indexed reads.

The [diagnostic checks](level-2/diagnostics/README.md) compare rejected arguments, returns, selected procedures, checked departures and custody across commands. They also check recovery in both readers under a two-error limit.

The [bound report actions](level-2/nominal-action-arguments/README.md) retain nominal results through partial application, invocation after a desk move and a change of incoming bindings.

The [saved report actions](level-2/saved-report-actions/README.md) reopen two regional images. They distinguish repeated selections with independent receiver values, compatible report actions and separate batch actions.

The [argument sending and receiving clients](level-2/argument-defaults/README.md) exercise labelled selection, caller and entry defaults, transfer cleanup, failure destinations and retained targets. CheckMode distinguishes the two times a default can read the active installation.

The [explicit tail transfer clients](level-2/tail-transfer/README.md) exercise cleanup, surviving owners, discarded calls and mutual transfers ending in a forwarded callback. [Callback transfers](level-2/callback-transfers/README.md) exercise both return destinations, moving captures and rejection during action composition. The [parser depth check](level-3/stored-expression-rule/README.md#pending-calls-and-operators) measures native stack separately from unfinished grammar work and AST storage. All three use the same stack observer.

Run [the borrowed member result](level-2/borrowed-member-result/__main__.cod) with `--run`. [Snapshot](level-2/borrowed-member-result/Snapshot.cod) imports [Session](level-2/borrowed-member-result/Session.cod) and extends it. Selecting the same method directly and through [a rename](level-2/borrowed-member-result/Reports.cod) gives one method. The bare function and [a client with its own selected extension](level-2/borrowed-member-result/Alternate.cod) each return 99. A [base-only client](level-2/borrowed-member-result/BaseOnly.cod) uses dotted syntax for its local free function and reads 8 and 91 from the two arguments. [Mixing owners in that call](level-2/borrowed-member-result/OtherArgument.cod) must fail at `other.issue`. The snapshot method saves 41 in the receiver’s region. After a backing move, the saved value still reads 41 directly and through a helper. `bundle.visit()` reads the updated 42 exactly once. Expect `41` at both widths, then `77` twice when only the roots fit and the visitor stays uncalled.

[Selecting both extensions](level-2/borrowed-member-result/Conflict.cod) in one module must identify both definitions even without a call. A [using-only client](level-2/borrowed-member-result/UsingOnly.cod) cannot define a new method. Check that [a different run](level-2/borrowed-member-result/OtherRun.cod), [missing allocation authority](level-2/borrowed-member-result/NoAuthority.cod), [a write through the readonly result](level-2/borrowed-member-result/Readonly.cod) and [a write through the visitor’s readonly loan](level-2/borrowed-member-result/ReadonlyOffer.cod) all fail. See [CoD visibility and family identity](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#visibility-and-family-identity) and [named dotted calls](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#named-dotted-calls).

Run [the imported Rune result](level-2/rune-result/__main__.cod) with `--run` at either pointer width. Expect `9`, `13` and `41` for the two empty arms and a four-byte rocket starting at byte 37. This isolates the independent sum returned by an ordinary function before the [operator scanner](level-3/authored-operators/README.md#utf-8-operator-comparison) reads actual UTF-8. [An integer field initializer](level-2/rune-result/IntegerField.cod) and [a procedure call inside the producer](level-2/rune-result/ImpureResult.cod) must both be rejected. [CoD result rules](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/ResultsAndCleanup.md#structural-results-and-receiving-lists)

Run `bash workloads/level-2/booter-cli/check.sh build/checked/bin/cod-booter` to check option parsing and hosted argument forwarding through the normal booter entry point.

The [conditional loop control](level-2/booter-cli/conditional-loop/Control.cod) exercises short-circuit tests, local transfers, cleanup, generator feedback and a million iterations. Run `bash workloads/level-2/booter-cli/conditional-loop/check.sh build/checked/bin/cod-booter` for both widths and the rejected transfers. The [hosted entry](level-2/booter-cli/conditional-loop/__main__.cod) prints `41` and `134234`. The second trace checks that a case resumes at the next arm after an inner loop exits and a finalizer runs.

For the seed, translate [Seed.cod](level-2/booter-cli/conditional-loop/Seed.cod) and the [two-cursor text prefix check](level-2/booter-cli/seed-view/Prefix.cod) separately with `cod-seed --translate`, `--emit-llvm` and `--emit-c-provider`. Link each result and its generated provider with the [C observer](level-2/booter-cli/conditional-loop/observe.c) and `libcod-runtime.a`. Each prints `41` at either pointer width. [Conditional loops](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Iteration.md#conditional-loops)

The [lexical-record reader workload](level-2/booter-cli/CheckViewSyntax.cod) checks owner order, component qualifiers, labelled returns, cursor bindings and receiver syntax at both owner widths. Run it with `cod-booter --run`. It prints `1` four times.

Run `bash workloads/level-2/booter-cli/check-view-declarations.sh build/bin/cod-booter` to check nominal view declarations, labelled results, cursor field access and the named String iterator declaration.

[Operations on lexical records](level-2/knowhow/views) exercise free implementations selected by a constrained caller and forwarded through a second module.

[Nominal brands](level-2/nominal-brands/README.md) cover selected methods, traversal, the first spelling of a stock key and the distinction between a knowhow head and its operation.
