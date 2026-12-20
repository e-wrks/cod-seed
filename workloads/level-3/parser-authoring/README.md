# Authoring a manifest reader

## Regular compiler checks

[Regular.cod](Regular.cod) uses the bundled Parsing cap, adds the
application draft in Manifest and constructs the configured frame and
body receivers in one rooted grammar. One Plan holds the five-way
choice. The caller receives Parsed through an ordinary call to read.
After `end_line()` succeeds the reader finishes the extent and
publishes the three byte spans with `root <- scratch`. The [v0.6.0
bits transfer](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/Transfer.md#intrinsic-transfer)
copies the six offsets into the caller's existing node. The replay
follows `copy spare from first` with `copy x from y junk`. Both scratch
names change on the second line. The failure at byte 36 leaves the
first node intact, including after the parse region closes.

The [bundled monad entry](../../../booter/library/monad/__modu__.cod) re-exports
the [defining operations](../../../booter/library/monad/Operations.cod).
The reader keeps its original infix expression. The [old staging step](https://github.com/e-wrks/cod-seed/tree/ca2269d679401abfe8ff8fd4bc40800d2060ae88/workloads/level-3/parser-authoring/operations.py) is retired.

Run from the repository root with a matching regular build.

```sh
python3 -B workloads/level-3/parser-authoring/regular.py build
```

The replay checks declarations and providers, links the reader with
the file primitives and compares every output field at both regional
widths. For a direct copy control it keeps just the copy rule. The invalid line starts at byte 14 and the next copy at 22.
Two additional runs invoke message and payload independently from a
temporary local owner. Each reads one byte, diagnoses a missing byte
at 6 with its own label and reaches the next success at 7. No changes
to the bundled library are required.

The normal checks select the Monad and Alternative implementations
through the parser module and the operations through monad. Only
provider changes for comparison run in a disposable library copy.
The grammar uses the [v0.5.2 manifest expression](https://github.com/e-wrks/cod-lang/blob/v0.5.2/design/ParserCombinatorLibSupport.md#stateless-rules-as-operands).
The mapper comes from the regular library. A direct sequencing body
and two providers returning opposite operands expose the selected
rules through Plan. These controls exercise placement, storage and
invocation. They do not exercise the parser's retry policy.

With note first, the reader sees three bytes for 界, a missing note
byte at 22 and a zero-length success starting at 23. With frame first,
the error is at 28 and the zero-length frame starts at 29. Returning
the right operand at each choice selects route for both lines.

The full run uses the checked [parser providers](../../../booter/library/pcl/Rules.cod)
and [ordinary choice](../../../booter/library/pcl/Choice.cod) under the
[adopted operations](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#parser-choice-and-sequencing).
It compares [seven rows](frames.expected) at both widths. On the
second line of [the input](frames.manifest), the inline rule has read
the frame name before it misses the opening bracket. The reference
rule retries from the beginning of the line. A cut after the opening
bracket on the third line preserves the payload error at byte 60.
The next frame has an empty payload. The grammar reports both copies
and routes as successes even though the actions return false.

The same executable reads the earlier [21 changes](../transfer-manifest/authoring/changes.manifest),
[spacing cases](../transfer-manifest/authoring/trivia.manifest) and
[shared prefix](group.manifest) at both widths. For `copycat` the failed
keyword boundary is at 347. For `frame dispatch ?` both `[` and `=` are
expected at 15. The recovered copy spans bytes 17 through 41 inclusive.

[Crossing](Crossing.cod) checks the cut across a zero-valued bind.
The inner choice retries in the continuation. In the outer choice a
successful false ends the search, a committed rejection preserves 41
and an ordinary rejection restores byte zero before fallback. The 9
precedes all child entries. The replay also mutates the provider's
constructor, result handling and checked exits with the plan unused.
The current supplier bodies support scalar delivery. The separate
Ordinary tests exercise view and loan handoffs.

The movement control grows the returned grammar before either run,
once per graph width. The [observer](../fixity-expressions/observe_move.c)
requires a real move. Each plan must still give the seven expected
rows twice. [Fresh](Fresh.cod) first catches a separate token miss.
The next bind starts with an effect-free false and must still call
the continuation, returning 7 at byte 1. [Hints](Hints.cod) compares
both choice groupings. The later miss keeps w and y at entry, x at
byte 1 on exhaustion and just y at byte 1 after consumption.
[BoundCleanup](BoundCleanup.cod) throws during each of the producer,
continuation and fallback cleanups in turn. Each handler must see 52
and the old answer 41. Only ordinary rejection enters the fallback.

### Regular reader cost and scope

The [short review](../../pcl.sh) uses this same grammar. Adding copy
changes six nonblank lines and removes one. Exchanging the frame rules
or changing the byte limit each replaces one line. The reader uses three
configured receivers, four stateless rules and one plain mapper. It
performs two binds, two mappings and four choices to prepare the plan.
No rule implements a checkpoint or inspects a session outcome.

At [2baeec4](https://github.com/e-wrks/cod-seed/tree/2baeec4), the
[storage observer](../declarative/observe_storage.c) counted 12 requests
for 282 bytes in the 32-bit grammar, 344 bytes used including the root,
alignment and other layout costs. Each run allocated one 48-byte result
and made 58 scratch requests. Those requested 1,302 bytes with four-byte
offsets and 1,714 with eight-byte offsets. The object’s executable text
was 846,595 bytes on the Linux x86-64 host. These figures cover the
seven lines above. The separate move control adds a one-megabyte array.

The bind receiver starts the producer with a fresh outcome and saves
the byte position in one local word. On success the library passes
that position to the continuation boundary. A later empty step cannot
erase earlier consumption. The compiler checks both helper signatures
and their required symbols, including when the plan stays idle. The
[replay](regular.py) changes the preparation helper’s name, arity and
output requirement independently. The name change succeeds. An added
parameter or a print requirement outside Parsing rejects the provider.

The same bundled root supplies both operations and the function mapper. The operation checks cover the
factory, constructor, fields and calls in [Rules](../../../booter/library/pcl/Rules.cod).
They do not establish support for arbitrary generic provider bodies.
The two scalar flags that track a pending return stay lexical. No extra
parser-state field is stored in Plan.

## Earlier comparison

The [earlier private runner](https://github.com/e-wrks/cod-seed/blob/5d26a7b6a18ef4f497704210e0b4c5c9f6ff945f/workloads/pcl.sh) uses its matching checkout. Compare the [seven lines](frames.manifest) with the [rule bodies](Reader.cod#L20-L63). A length of zero is a successful read. The body takes exactly three bytes for `界`, and a short body leaves the previous result intact.

Call [`cut()`](cut#inferring-the-update) once the delimiter distinguishes an inline frame from a reference. Returning a length through `>>=` keeps that decision in force while the body reads the payload. The next line gets a fresh choice.

The [working grammar](Reader.cod#L65-L83) uses the [local action decision in #77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7864852763). Write `Parsing::action` when presenting a receiver under Parsing. Write `action` alone when the initializer already establishes the action. The first eight locals and the [scoped plan](Reader.cod#L172-L181) infer their invocation signatures. The three composed locals retain the selected operations. This private grammar still uses a nominal Parsing marker.

```cod
Parsing::action frameLength = make InlineFrame(limit) in g
Parsing::action message = make Body(true) in g
Parsing::action payload = make Body(false) in g
```

```cod
action note = (noteLength >>= message) <&> isEmpty
action frame = (frameLength >>= payload) <&> isEmpty
action rule = note <|> frame <|> reference <|> copy <|> route
```

## One owner with a plan root

[The factory](Reader.cod#L65-L83) builds all five rules under a construction-local owner `g`. Its last initializer stores the completed choice in the actual plan and binds the required root. The caller receives one owner. It can find the entry point after every local in the factory has gone out of scope.

```cod
region Grammar { ref plan:const Plan }
```

[The caller](Reader.cod#L221-L225) lends the same plan for each run. The widths below belong to each run's scratch and result regions. Neither controls the width of the grammar.

```cod
proc run(source:const SourceBytes in S, lines:const SourceLines in S) -> void ∀[const owner S] {
    own region grammar:Grammar <- prepare_grammar(65535)
    consume(grammar.plan, source, lines, 32)
    consume(grammar.plan, source, lines, 64)
}
```

The factory takes just the limit. It never borrows the input, parser session or result node. The runner keeps the grammar live until both borrows end. The [visit probe](visits.diff) prints 9 once after the owner returns, before any leaf runs. The [storage observer](../declarative/observe_storage.c) sees both scratch and result pairs released before the single grammar release. This is a RAM example. It makes no claim about persistent compatibility or a root requirement on scratch. See [Give a region named entry points](https://github.com/e-wrks/cod-lang/blob/54c8d502f4a78e098eeee7af21918889dcfd6cd3/docs/IdiomaticCoD.md#give-a-region-named-entry-points), [v0.5.0 Regions § Root access and owner roles](https://github.com/e-wrks/cod-lang/blob/v0.5.0/spec/Regions.md#root-access-and-owner-roles) and the [authoring question](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7865010946).

[Add copy](copy.diff) by giving the rule a receiver and a position in the grammar. The [reordered reference](reverse.diff) can read the same prefix as an inline frame. The [limit edit](small.diff) changes only `prepare_grammar(65535)` to `prepare_grammar(3)`.

## Give the limit once

In [InlineFrame](Reader.cod#L25-L34), the same number controls acceptance and the overflow message.

```cod
lexeme("[")
cut()
val n <- byte_count(self.maximum, "payload length")
described("closing payload bracket") {{ lexeme("]") }}
return n
```

At limit 3, both runs reject the length 4 at bytes 14 and 56 of [the example](frames.manifest) with `payload length exceeds 3 bytes`. At 1 the message ends in `1 byte`. The reader accepts zero, recovers at the next line and never publishes a partial frame. A missing digit still expects `payload length`. If digits run directly into an unexpected token, the diagnostic retains the digit hint alongside the closing bracket label.

[Note](Reader.cod#L20-L24) uses `byte_count(3, "note length", "note")`. The third argument names the subject for `note exceeds 3 bytes` while preserving the label `note length`. For custom wording use [`number(1, "length", "overflow")`](cut/Frames.cod#L17). The [old example](https://github.com/e-wrks/cod-seed/blob/b8a5210daa8a34477bc8831aab01ba1e1422fc1f/workloads/level-3/parser-authoring/Reader.cod#L31) kept a second literal in the diagnostic. Changing just its factory argument to 3 still printed 65535.

## Boundaries and costs

The private [boundary](pcl/Boundary.cod) owns session installation, sequencing, labels, guarded child entry, delimiters and recovery. Each child starts fresh. The existing ordered-choice and continuation operations retain their own checkpoints, consumption and hints. The closing delimiter succeeds before the [node](Tree.cod) is updated. The application keeps a scratch draft and one reusable result node per run. It streams observations of accepted declarations. Keeping every node for later inspection would need a different allocation policy.

The [guarded provider](../private-profile/guarded/pcl/Alternative.cod) has a [private edit](passage.diff) for the argument relation and trailing suppliers. [Monad](monad/__modu__.cod) re-exports the operations and implements mapping via the selected bind. The actual mapper is a receiver-bound pure function. Its private parameter accepts an action, so the narrower general mapping contract remains open. See v0.5.0 [Monad, Proposed capabilities for composition](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/libraries/Monad.md#proposed-capabilities-for-composition) and [Calls, Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#passability-at-an-action-parameter).

The driver calls the real [view-taking plan](Reader.cod#L85-L121) with fresh S, P and N. It receives `Parsed[S,N]` with a live readonly source and node, saved end, kind and emptiness. Inside the plan, niladic operations use the installed session and draft. Two scalar delivery slots support guarded bind. The mixed view crosses the plan call. It does not traverse a generic choice payload. The nested test explicitly forwards the three scalar fields and re-exposes the caller's two targets after the handler returns. All five alternatives share the draft, stored plan and per-line handler. Passing the mixed action through every driver formal remains outside the earlier multi-argument call profile. See [Calls, Owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation).

[Counts](costs.py) include imports, comments and every nonblank line. Each edit is relative to the indicated preceding version.

| Complete edit | CoD reader |
| --- | ---: |
| Three rules | 212 |
| Add bounded notes | 222 (+13/−3) |
| Add copy | 229 (+8/−1) |
| Reorder, reverse or right-group from copy | 229 (+1/−1) |
| Smaller maximum from copy | 229 (+1/−1)  |

The copy reader has 229 nonblank lines and 9,817 bytes. Moving the plan and factory beside the leaves and composing each bind directly with its map saves two intermediate bindings from [3b3d3a7](https://github.com/e-wrks/cod-seed/tree/3b3d3a7/workloads/level-3/parser-authoring). The first 78 nonblank lines comprise 16 for imports and naming, 44 for leaves and 18 for the plan and factory. Result transport takes 36 more, observation 46, the runner 47, the owner handoff five and opening input 17. Add two lines for Node and 137 boundary, 59 provider, 14 requirement and seven mapping/re-export lines, giving 448 CoD lines above the shared primitives. The display and checks stay outside the grammar. The [review command](../../pcl.sh) takes 67 nonblank lines, [shared staging](stage.sh) 22 and [display](show.py) 28. These counts exclude the existing trace decoders and the compiler build.

The [storage observer](../declarative/observe_storage.c) counts 17 reservations for 301 bytes in the grammar, 328 bytes used with a four-byte root or 336 with an eight-byte root. The linked inputs use 814,147 and 814,227 bytes of object `.text` respectively. Each result node takes one 48-byte request. On the 21 changes the two scratch widths now use 259 requests for 5,574 or 7,462 bytes including retries and retained expectations. See the [earlier measurement](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/parser-authoring#boundaries-and-costs) for the 198 requests with consumption-based choice. The source and C runtime are outside these counts.

### Byte-count support and replay

Use a [prepared private driver](../private-profile#build-and-verify) from the repository root. This command needs no reference library or sibling checkout.

```bash
bash workloads/level-3/parser-authoring/verify.sh "$driver" --byte-limit
```

The [focused check](ByteCount.cod) compares the message bytes, first unconsumed offset and destination, including the 20-digit overflow above UInt64. The [driver](verify.sh) links a complete reader with limit 1 and compares the generated and literal wording paths. The [custom reader](pcl/Boundary.cod#L65-L72) remains available.

* Against [b8a5210](https://github.com/e-wrks/cod-seed/tree/b8a5210daa8a34477bc8831aab01ba1e1422fc1f/workloads/level-3/parser-authoring), changing the import and two calls saves 42 source bytes. The private boundary adds 12 nonblank lines and the [staged byte reader](byte-count.diff) adds 38 net. The scanner still checks the quotient and remainder before each digit. Formatting occurs only on overflow. The other token readers keep their chosen wording.
* The private library writes the number to one local builder using [v0.5.1 String § Building and rendering](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/libraries/String.md#building-and-rendering). Only the completed message is copied into the diagnostic. The generated reader adds 12,288 bytes of object `.text` at either grammar width. Parse-region requests and bytes match the earlier reader on the changes file.
* The optional [Linux observer](observe_format.c) counts builder calls and malloc, calloc and realloc requests from linked objects. Byte totals include buffer growth and do not measure peak memory. Across two runs of `frame a [2]:xy` with limit 1, the literal control used 10 requests for 599 bytes and the generated text used 20 for 935. Each failure added one builder, one finished string and five requests totaling 168 bytes. Success with zero and failure without digits added none. The script compares raw results and all regional counts on each input.
* At 65535, one overflow added 10 requests for 341 bytes. The [chained concatenation control](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7871604777), adapted to the same single diagnostic, used four builders and 16 extra requests for 557 bytes. This comparison used `frame a [65536]:` with a final newline against the original literal reader. Transient formatting costs depend on the spelling and the number of digits.

<details>
<summary>Separate compiler checks, historical controls and Megaparsec replay</summary>

## Qualified locals

The decision updates the inferred-signature local in [v0.5.0 Calls § Asserting and forwarding a cap](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#asserting-and-forwarding-a-cap). The cap identifies the promised ceiling. Selecting an action neither runs the receiver nor installs its symbols. Full signatures, formals, fields, results and applied evidence keep their own forms. The [previous spelling comparison](https://github.com/e-wrks/cod-seed/tree/2202ca07ebe95b60d69e81bdddd06b6ebda2afa8/workloads/level-3/parser-authoring) is archived. This private build leaves [grammar review and production](https://github.com/e-wrks/cod-effects/issues/10) open.

[Relay](Relay.cod) uses a declared cap parameter in a local binding. The owner and the selected invocation travel with the argument.

```cod
proc keep(action p:[-> UInt64] with M in G)
    -> action[-> UInt64] with M in G ∀[cap M, const owner G] {
    M::action saved = p
    return saved
}
```

The qualified call `Parsing::action()` prints 19. The two price receivers are selected before any boost is supplied. The shared generic reader prints 42 and 78 under boosts of 2 and 8. A fresh invocation of the first selection then prints 42 again. Price and Other include the same member from Rate. Neither is a substitute for the other. Omitting the first supply fails at command entry, and exchanging independent cap roles fails even in an unused helper.

At a statement boundary the reader recognizes a name, the single token `::`, contextual `action`, a binding name and `=`. Spaces, comments and line breaks may separate tokens. The [controls](idioms.py) use a method call immediately followed by a presentation with the same qualifier. They also cover ordinary casts of a value named `action`, grouping, qualified symbols named `@action` and adjacency after an operand or placement owner. No extra separator is needed on any of the nine declarations. The nine presentations still save four bytes each compared with the retired suffix. A lone name cannot be split off as a statement before a receiver declaration. This prevents a discarded type witness followed by an unintended bare copy.

**Parser boundary.** The grammar uses the private nominal marker `export type Parsing` and inferred session and rejection needs. The author picks that presentation explicitly. Omitting it from any one of the eight raw leaves fails even with the parent and later use. A bare `action saved = frameLength` can be forwarded again before binding. The plan also runs as `action parse = plan` for direct invocation alone, without a cap promise. Explicit positional [S, P, N] and [reordered public labels](nested.inc#L23-L31) preserve the independent owner roles. G remains fixed.

[Presentation](Presentation.cod) instead uses real local caps. Construction before supply and bare forwarding give 42 under a later boost of 2. A silent method fits Quiet, Price and Other separately. The latter two still require boost at invocation and cannot replace each other on an established action. An insufficient ceiling fails at the unused presentation even with ambient supply. A second call operator stops at the binding with code 186, a conservative profile limit without a detailed overload diagnostic. A scalar receiver named before presentation still requires its written signature. [Replacing the parser marker itself](parser-cap.py) with an empty exported cap stops on the first leaf at 107:9. Publishing the rejection requirement stops at Alternative 36:50, inside the stored continuation. A full signature under an imported empty cap can be invoked directly and gives 40. Copying it with either `action y = x` or `Free::action y = x` reaches a generic specialization limit. The same copy under a local cap gives 40.

## Constructor, callback and literal choices

[Storage § Nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Storage.md#nominal-declarations-and-construction) guides the two single-line constructors. InlineFrame gets the caller's maximum. Body gets true for notes and false for frames. Each completes in g before any parser invocation. Fieldless leaves use empty initialization. A zero-field Note constructor still stops at its call. Plan stores an action and Node embeds imported ByteSpan products, outside these scalar constructors. The [ordering control](../../level-2/nominal-layouts/Prepare.cod) uses the current declaration introducer and preserves refused reservation, failed preparation, failed assertion and written send order.

[Trailing callbacks](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/design/SymbolicDynamicScope.md#trailing-callback-arguments) fill the first here parameter, including in the boundary and guarded provider. With two suppliers, the second is written inside the call. The trailing block runs first on entry to ordered choice or bind. [Callbacks](Callbacks.cod) evaluates two reversed labelled arguments in written order. Double braces return 7 locally, run cleanup 4, resume at 5, clean up at 6 and deliver 10. A single brace returns 41 to the supplier, skipping 5 and retaining 6.

```cod
described("closing payload bracket") {{ lexeme("]") }}
```

The [smaller limit](small.diff) calls `prepare_grammar(3)`. [Numeric inference](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Source.md#numeric-inference-and-text-literals) leaves two integer annotations in the main reader, down from 37. The saved mutable end needs a UInt64 place. One conditional arm needs an anchor because this profile cannot propagate the print parameter into both branches. Byte-to-word conversions remain explicit. Related probes retain anchors for mutable counters, scalar installation and here returns where the private checker otherwise defaults to Int64. In [Numbers](Numbers.cod) 1 needs a discriminator, 256 selects UInt64 unaided, and 3 needs the Limit brand. Negative unsigned bounds fail before execution.

## Replay

Use the [private build prerequisites](../private-profile/README.md#build-and-verify) and a GHC package environment containing megaparsec-9.8.3. This run used GHC 9.10.3. Run serially from the checkout root. Nothing is installed.

```bash
set -euo pipefail
level=workloads/level-3
d=$level/private-profile
trial=$(mktemp -d /ws/EvtWorks/cod-stages/parser-authoring.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/build.sh" "$trial"
bash "$d/check.sh" "$trial"
bash "$level/native-bind/verify.sh" "$trial"
bash "$level/parser-authoring/verify.sh" "$trial"
```

The last command assembles a disposable library and checks the actual files. [Reference assembly](reference.sh) selects the original Haskell reader at [16e6c8e](https://github.com/e-wrks/cod-seed/tree/16e6c8ef4ef45ce07109890c087a9f0ba60be8ce/workloads/level-3/transfer-manifest), applies the same [authoring deltas](../transfer-manifest/authoring) and builds each full program. [Verification](verify.sh) walks the CoD patches back to the three-rule reader, reapplies them and compares the copy version byte for byte. Both comparisons use the usual [span and diagnostic projection](../transfer-manifest/authoring/rows.py). It sorts expectations and retains the byte offset, categories, messages and all three spans. It does not compare pretty printing.

The historical [configured, mixed and static controls](../composition) retain their own reader and installed compiler. To run them separately with the sibling effects history available, use the same shell after the preceding commands.

```bash
mkdir -p "$trial/examples/dependent-rules"
git -C ../cod-effects show 386ff77e0897add442b05ab4e27b26ccc5c1a643:papers/examples/dependent-rules/probe.expected \
    > "$trial/examples/dependent-rules/probe.expected"
TMPDIR="$trial" bash "$level/composition/check.sh" "$trial/examples"
```

## Outward callback cleanup

The [callback regression](idioms.py) keeps [Callbacks.cod](Callbacks.cod) intact and changes just the single-brace supplier in `outward`. Both spellings pass declaration checking and provider generation and run directly with the private driver.

```cod
return apply(parameter(1) -> b, parameter(2) -> a) {
    defer { behave @print(8) }
    return 41:UInt64
}
```

```cod
return apply(() => { defer { behave @print(8) }; return 41:UInt64 },
             parameter(1) -> b, parameter(2) -> a)
```

The full output is `1 2 3 4 5 6 10 1 2 3 6 8 41`. The first call returns from the double-brace body to the helper. In the second, the return belongs to the supplier. The helper drains 6 and the outer procedure drains 8 before delivering 41. A second registration gives 9 then 8. Changing the return source to a variable and printing its new value during cleanup gives 9 then the pending 41. A Boolean sent to b fails in either spelling and leaves no provider. See v0.5.0 [Direct lexical access](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#direct-lexical-access) and [Deferred failures and return state](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/ResultsAndCleanup.md#deferred-failures-and-return-state).

At [a03c600](https://github.com/e-wrks/cod-seed/tree/a03c6007d9475b085bc04bfa3d1445ba4b57bda8/workloads/level-3/parser-authoring) the first two commands succeeded but both hosted links failed. Dynamic defer storage referenced the runtime archive, whose source reporter calls `cod_lang_exception_site`. A defer-only object lacked that definition. The private LLVM emitter now supplies the ordinary null-context definition at validated record allocation. The existing helper emits it once. No change to callback lowering, exception policy or the runtime. The two objects reference only allocation and release among CoD runtime operations. Each now defines one hook. No caller adapter or other operation supplies it.

For just the small controls after building, use an empty scratch directory. The symbol check uses `nm` on this Linux host.

```bash
checks=$(mktemp -d "$trial/callback.XXXXXXXX")
python3 -B "$level/parser-authoring/idioms.py" "$trial/build/bin/cod-booter" "$checks"
```

The private bridge takes two C compilations and an archive step, measured together at 0.8 seconds here. The archive stayed at 172,160 bytes. On identical input paths the original callback object remained byte-identical. For the added defer, trailing object text went from 5,181 to 5,187 bytes and inline from 5,197 to 5,203. Each object grew by 96 bytes including metadata. These measurements concern ordinary native objects on this host.

The [2202ca0 correction](https://github.com/e-wrks/cod-seed/commit/2202ca07ebe95b60d69e81bdddd06b6ebda2afa8) repeated the 258 small commands, both symbol checks and the 25 private controls on a fresh build. Relinking the original driver object with only the corrected bridge produced the same callback objects as that build. With source paths fixed, all 17 grammar and control objects matched a03c600 byte for byte, covering the eight full grammars, Edges, visits, reentry and the six additional reader variants. The current replay repeats the eight full grammars and keeps only the three reader variants that exercise forwarding and invocation.

## What the edits do

| Complete edit | CoD reader | Haskell reference |
| --- | ---: | ---: |
| Three rules | 212 | 301 |
| Add bounded notes | 222 (+13/−3) | 313 (+21/−9) |
| Add copy | 229 (+8/−1) | 320 (+8/−1) |
| Reorder, reverse or right-group from copy | 229 (+1/−1) | 320 (+1/−1) |
| Smaller maximum from copy | 229 (+1/−1) | 320 (+1/−1) |

Separate probes include 127 lines for Edges, 61 for reentry, 23 for callbacks, 17 for cap presentation, 35 for generic forwarding and nine for numbers. The 320-line Haskell file includes 202 lines of reporting, drivers and additional controls.

Every grammar runs on [changes](../transfer-manifest/authoring/changes.manifest), [trivia](../transfer-manifest/authoring/trivia.manifest), [order](../declarative/order.manifest), [group](group.manifest), [fields](fields.manifest) and [visits](visits.manifest). There are 54 declarations per grammar, including an unterminated final line. The CoD driver builds one plan per file and repeats with fresh 32-bit and 64-bit parser and result regions. The seven complete readers produce 756 projected rows. Two-step forwarding, a direct view call and positional owner arguments add 324. [Verification](verify.sh) first checks the independent Haskell projection, then accounts for [two diagnostic differences](../parser-backtracking) on the CoD side. For the reversed grammar the reference uses its own explicit `try`. The observer also checks distinct owner releases.

* In [both orders](reverse.diff), the same [first four lines](frames.manifest) give a frame [0,20), a reference [21,43), a short payload at 60 and another frame [61,74). The former author retry edit disappears. Before either delimiter, ordinary rejection admits the next arm. After the cut the reader reports the selected error. A successful choice stays closed when a later operation fails.
* On `frame dispatch ?` followed by a copy, both associations expect `=` and `[` at 15 and recover [17,42). On `ab`, [Edges](Edges.cod) visits all three children once in order. Both groupings restore 0 and report `!` at 2. An empty miss on `m` followed by a pure zero stops without entering the third arm. A subsequent miss on `y` preserves both expectations at 0.
* [Limits](limits.diff) adds notes capped at three bytes. `note short 3:界` succeeds. [Reducing the frame limit](small.diff) updates the diagnostic from the same argument. A missing closing bracket immediately after digits preserves the decimal hint. With intervening space only the bracket remains. Horizontal space before the colon is trivia. Space after it is payload.
* The [instrumented reader](visits.diff) turns the pure mapper into a procedure to print visits. The first event follows delivery of the grammar. For `note zero 0:` and `note valid 2:xy` it observes length, body, cleanup, mapper, then true or false respectively. Both stop there. For `4:ABCD` and a missing length only the length reader enters. For `2:x` the body enters and cleans up, and mapping is skipped. Every recovered failure checks the previous published end. The successful fallback cases visit three, four and five rules respectively.
* In Edges the producer consumes `a`, prepares zero, then its finally clause throws. The trace ends with 50, 51, 52, 41, 1 for entry, cleanup, the checked handler, the original pending value and cursor. Neither continuation nor fallback enters. The [nested run](nested.inc) reuses the outer plan at a nonzero cursor with a second source, fresh scratch and a separate result tree. It returns through reordered owner labels, closes scratch and observes the live root and source after writes of 77 and 90. The saved end stays 20. The outer cursor and remaining rows agree with a run without reentry.

## Compiler verification

The earlier ef2390b driver stopped at 107:25 on the first qualified local in the region. A control with all eight signatures written out and local separators already ran both passes. The [private compiler change](../private-profile/compiler.patch) routes a qualified action head in an initializer through the existing local reader and recognizes the next action declaration without a semicolon. The existing scope, region initialization, action storage and lowering paths suffice. ExpressionParser changes by +8/−2 lines. Driver object `.text` grew from 132,360,335 to 132,364,095 bytes. No seed, runtime, installation or library change.

The real reader rejects a missing plan or an InlineFrame in its place at the region construction, an unknown root at its label and a write through the readonly plan at the assignment. Using the construction-local g in the caller fails name resolution. A local action inserted inside the ordinary Plan field initializer also rejects. In this profile a later unrelated error after either of the first two failures is still hidden. Keep the explicit placement `plan = make Plan in g { read = rule }`. Omitting `in g` stops at the generic constructor. The separate runner gives the owner a normal procedure scope. Declaring it directly in the single-brace source callback requires a scope, and an explicit inner scope in the written-signature control reached completion code 3.

The private path keeps the earlier implementation boundaries.

1. ExpressionParser keeps statement starts separate from postfix expressions. NameResolution resolves the requested cap, propagates the lexical scope of a trailing supplier and delays contextual integer typing. OperandChecking uses the resolved builtin print identity, the checked view component or the UInt64 range peer.
2. NativeDeclarations admits a single bool in its own aligned regional word on this little-endian profile. Abstract conformance adds no storage. Packed neighbours and embedded storage retain their prior restrictions. No portable packed layout change is implied.
3. GenericInterfaces publishes the unique local scalar operator of a placed construction and records the first supplied body in its formal position. OperandChecking keeps the checked recipe through copies while giving each local its own storage. Scoped invocation reads the method's ordered readonly roles after excluding the receiver. The scalar inference path covers the demonstrated niladic and unary UInt64 and bool cases and a single checked departure. General signatures and forwarding under imported caps remain open.
4. The reader uses declaration checking, C provider generation, object emission and linking with the checkout's file providers. A bare hosted file reader lacks those implementations. Edges uses hosted execution. The [28 reader negatives and limits](negative.py) run through declarations, provider generation and hosting. The wrong bind retains a later independent error in both checking modes. Incomplete coverage remains explicit where reported. No rejected provider was emitted.
5. The 288 focused commands, two callback object inspections and six parser-cap limit checks run separately. [Native bind](../native-bind) retained 259 commands and 31 links, plus 25 private controls. All 50 installation hashes matched.

</details>
