# Authoring a manifest reader

The [working grammar](Reader.cod#L103-L122) uses the [local action decision in #77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7864852763). Write `Parsing::action` when presenting a receiver under Parsing. Write `action` alone when the initializer already establishes the action. The first eight locals and the [scoped plan](Reader.cod#L174-L182) infer their invocation signatures. Five compositions retain established evidence.

```cod
Parsing::action frameLength = make InlineFrame(limit) in g
Parsing::action message = make Body(true) in g
Parsing::action payload = make Body(false) in g
```

```cod
action counted = noteLength >>= message
action note = counted <&> isEmpty
action countedFrame = frameLength >>= payload
action frame = countedFrame <&> isEmpty
action rule = note <|> frame <|> reference <|> copy <|> route
```

## One owner with a plan root

[The factory](Reader.cod#L103-L122) builds all five rules under a construction-local owner `g`. Its last initializer stores the completed choice in the actual plan and binds the required root. The caller receives one owner. It can find the entry point after every local in the factory has gone out of scope.

```cod
region Grammar { ref plan:const Plan }
```

[The caller](Reader.cod#L222-L226) lends the same plan for each run. The widths below belong to each run's scratch and result regions. Neither controls the width of the grammar.

```cod
proc run(source:const SourceBytes in S, lines:const SourceLines in S) -> void ∀[const owner S] {
    own region grammar:Grammar <- prepare_grammar(65535)
    consume(grammar.plan, source, lines, 32)
    consume(grammar.plan, source, lines, 64)
}
```

The factory takes just the limit. It never borrows the input, parser session or result node. The runner keeps the grammar live until both borrows end. The [visit probe](visits.diff) prints 9 once after the owner returns, before any leaf runs. The [storage observer](../declarative/observe_storage.c) sees both scratch and result pairs released before the single grammar release. This is a RAM example. It makes no claim about persistent compatibility or a root requirement on scratch. See [Give a region named entry points](https://github.com/e-wrks/cod-lang/blob/54c8d502f4a78e098eeee7af21918889dcfd6cd3/docs/IdiomaticCoD.md#give-a-region-named-entry-points), [v0.5.0 Regions § Root access and owner roles](https://github.com/e-wrks/cod-lang/blob/v0.5.0/spec/Regions.md#root-access-and-owner-roles) and the [authoring question](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7865010946).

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
rewind() {{
    named("frame", "frame name")
    lexeme("=")
    target("source frame", 2):void
}}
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

Every grammar runs on [changes](../transfer-manifest/authoring/changes.manifest), [trivia](../transfer-manifest/authoring/trivia.manifest), [order](../declarative/order.manifest), [group](group.manifest), [fields](fields.manifest) and [visits](visits.manifest). There are 54 declarations per grammar, including an unterminated final line. The CoD driver builds one plan per file and repeats with fresh 32-bit and 64-bit parser and result regions. All 864 rows matched the Haskell observations across 96 runs. Two-step forwarding, a direct view call and positional owner arguments each repeated the six copy inputs for 324 additional matching rows. The observer also checks the distinct owner releases.

* On `frame first [4]:ABCD` followed by `copy dispatch from notice`, the five-rule version returns a frame [0,20) with payload [16,20) and an alias [21,46). [Reversing the two frame rules](reverse.diff) commits to the name and expects `=` at 12. Recovery still reads the alias. Wrapping that entire reference arm in `rewind` restores the frame. The regular inline rule only retries through the opening bracket. A bad digit after that bracket commits.
* On `frame dispatch ?` followed by the same copy, left association expects only `=` at 15. [Right association](right.diff) expects both `=` and `[` there. Both recover [17,42). On `ab`, [Edges](Edges.cod) visits the three children once in order. Both groupings finish at 1. The left grouping expects `r` at 1, the right expects `!` at 2, matching [Grouping.hs](../declarative/Grouping.hs). An empty miss on `m` followed by a pure zero stops without entering the third arm. A subsequent miss on `y` preserves both expectations at 0.
* [Limits](limits.diff) adds notes capped at three bytes. `note short 3:界` succeeds. [Reducing the frame limit](small.diff) changes both the argument and its diagnostic. A missing closing bracket immediately after digits preserves the decimal hint. With intervening space only the bracket remains. Horizontal space before the colon is trivia. Space after it is payload.
* The [instrumented reader](visits.diff) turns the pure mapper into a procedure to print visits. The first event follows delivery of the grammar. For `note zero 0:` and `note valid 2:xy` it observes length, body, cleanup, mapper, then true or false respectively. Both stop there. For `4:ABCD` and a missing length only the length reader enters. For `2:x` the body enters and cleans up, and mapping is skipped. Every recovered failure checks the previous published end. The successful fallback cases visit three, four and five rules respectively.
* In Edges the producer consumes `a`, prepares zero, then its finally clause throws. The trace ends with 50, 51, 52, 41, 1 for entry, cleanup, the checked handler, the original pending value and cursor. Neither continuation nor fallback enters. The [nested run](nested.inc) reuses the outer plan at a nonzero cursor with a second source, fresh scratch and a separate result tree. It returns through reordered owner labels, closes scratch and observes the live root and source after writes of 77 and 90. The saved end stays 20. The outer cursor and remaining rows agree with a run without reentry.

## Boundaries and costs

The private [boundary](pcl/Boundary.cod) owns session installation, straight-line commitment, attempt, labels, guarded child entry, delimiters and recovery. Each child starts fresh. The existing ordered-choice and continuation operations retain their own checkpoints, consumption and hints. The closing delimiter succeeds before the [node](Tree.cod) is updated. The application keeps a scratch draft and one reusable result node per run. It streams observations of accepted declarations. Keeping every node for later inspection would need a different allocation policy.

The [guarded provider](../private-profile/guarded/pcl/Alternative.cod) has a [private edit](passage.diff) for the argument relation and trailing suppliers. [Monad](monad/__modu__.cod) re-exports the operations and implements mapping via the selected bind. The actual mapper is a receiver-bound pure function. Its private parameter accepts an action, so the narrower general mapping contract remains open. See v0.5.0 [Monad, Proposed capabilities for composition](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/libraries/Monad.md#proposed-capabilities-for-composition) and [Calls, Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#passability-at-an-action-parameter).

The driver calls the real [view-taking plan](Reader.cod#L65-L102) with fresh S, P and N. It receives `Parsed[S,N]` with a live readonly source and node, saved end, kind and emptiness. Inside the plan, niladic operations use the installed session and draft. Two scalar delivery slots support guarded bind. The mixed view crosses the plan call. It does not traverse a generic choice payload. The nested test explicitly forwards the three scalar fields and re-exposes the caller's two targets after the handler returns. All five alternatives share the draft, stored plan and per-line handler. Passing the mixed action through every driver formal remains outside the earlier multi-argument call profile. See [Calls, Owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation).

[Counts](costs.py) include imports, comments and every nonblank line. Each edit is relative to the indicated preceding version.

| Complete edit | CoD reader | Haskell reference |
| --- | ---: | ---: |
| Three rules | 213 | 301 |
| Add bounded notes | 224 (+14/−3) | 313 (+21/−9) |
| Add copy | 231 (+8/−1) | 320 (+8/−1) |
| Reorder, reverse or right-group from copy | 231 (+1/−1) | 320 (+1/−1) |
| Retry from reverse | 234 (+6/−3) | 320 (+1/−1) |
| Smaller maximum from copy | 231 (+2/−2) | 320 (+1/−1) |

The copy reader uses 16 lines for imports and naming, 44 for leaves, 37 for result transport, 19 for the schema and factory, 46 for observation, 47 for the runner internals, five for the owner handoff and 17 for opening input. Compared with the [earlier local plan](https://github.com/e-wrks/cod-seed/blob/ef2390bc6f519462031a0087fc1fc20276aab055/workloads/level-3/parser-authoring/Reader.cod#L103-L121), moving the region declaration into the assembly section and separating the owner handoff takes four more nonblank lines overall, from 227 to 231. The source grows from 9,771 to 9,944 bytes. All edit deltas are unchanged. Add two lines for Node. Private support adds 121 boundary, 59 provider, 14 requirement and seven mapping/re-export lines, giving 434 total. Separate probes add 129 lines for Edges, 61 for reentry, 23 for callback control, 17 for cap presentation, 35 for generic forwarding and nine for numbers. The 320-line Haskell file includes 202 lines of reporting, drivers and additional controls. Neither total includes the underlying parsing library, compiler, native file services, test generator or the independent fault and reentry probes. The earlier installed copy readers separately measured 191 configured, 195 mixed and 191 static application lines before shared support and observation.

The replay compiles the earlier local plan and the new factory under the same private compiler, using equal-length file names and the 21 changes. The third run changes just the grammar to `make region(64:UInt64 -> ptr_bits) g:Grammar`. This option needs the explicit integer type in this profile. The observer reports the root extent separately from requests within the graph.

| Grammar | Root extent in bytes | Reservations | Requested bytes | Used bytes | Object `.text` in bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Empty schema, local plan | 1 | 17 | 301 | 328 | 736,035 |
| Required plan, default 32-bit owner | 4 | 17 | 301 | 328 | 737,267 |
| Required plan, 64-bit owner | 8 | 17 | 301 | 336 | 737,347 |

The factory and handoff add 1,232 bytes of executable text in this unoptimized build and no extra reservation. Each backing has 4,096 bytes of capacity. Without the copy rule, preparation took 15 requests for 268 bytes. Each result node took one 48-byte request. Parser scratch took 198 requests for 4,224 or 5,624 bytes at the two widths. These counts exclude the source and C runtime. Earlier configured, mixed and static preparations took 13 requests for 166, 187 and 194 bytes.

## Compiler verification

The earlier ef2390b driver stopped at 107:25 on the first qualified local in the region. A control with all eight signatures written out and local separators already ran both passes. The [private compiler change](../private-profile/compiler.patch) routes a qualified action head in an initializer through the existing local reader and recognizes the next action declaration without a semicolon. The existing scope, region initialization, action storage and lowering paths suffice. ExpressionParser changes by +8/−2 lines. Driver object `.text` grew from 132,360,335 to 132,364,095 bytes. No seed, runtime, installation or library change.

The real reader rejects a missing plan or an InlineFrame in its place at the region construction, an unknown root at its label and a write through the readonly plan at the assignment. Using the construction-local g in the caller fails name resolution. A local action inserted inside the ordinary Plan field initializer also rejects. In this profile a later unrelated error after either of the first two failures is still hidden. Keep the explicit placement `plan = make Plan in g { read = rule }`. Omitting `in g` stops at the generic constructor. The separate runner gives the owner a normal procedure scope. Declaring it directly in the single-brace source callback requires a scope, and an explicit inner scope in the written-signature control reached completion code 3.

The private path keeps the earlier implementation boundaries.

1. ExpressionParser keeps statement starts separate from postfix expressions. NameResolution resolves the requested cap, propagates the lexical scope of a trailing supplier and delays contextual integer typing. OperandChecking uses the resolved builtin print identity, the checked view component or the UInt64 range peer.
2. NativeDeclarations admits a single bool in its own aligned regional word on this little-endian profile. Abstract conformance adds no storage. Packed neighbours and embedded storage retain their prior restrictions. No portable packed layout change is implied.
3. GenericInterfaces publishes the unique local scalar operator of a placed construction and records the first supplied body in its formal position. OperandChecking keeps the checked recipe through copies while giving each local its own storage. Scoped invocation reads the method's ordered readonly roles after excluding the receiver. The scalar inference path covers the demonstrated niladic and unary UInt64 and bool cases and a single checked departure. General signatures and forwarding under imported caps remain open.
4. The reader uses declaration checking, C provider generation, object emission and linking with the checkout's file providers. A bare hosted file reader lacks those implementations. Edges uses hosted execution. The [28 reader negatives and limits](negative.py) run through declarations, provider generation and hosting. The wrong bind retains a later independent error in both checking modes. Incomplete coverage remains explicit where reported. No rejected provider was emitted.
5. The 288 focused commands, two callback object inspections and six parser-cap limit checks run separately. [Native bind](../native-bind) retained 259 commands and 31 links, plus 25 private controls. All 50 installation hashes matched.
