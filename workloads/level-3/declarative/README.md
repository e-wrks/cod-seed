# Composing the manifest reader

> **Regular replay.** This comparison uses [`either`](../../../booter/library/monad/__modu__.cod) to combine Boolean stop signals. The [infix reader](../parser-authoring/Regular.cod) instead selects `Alternative[Parsing]` through the manifest cap. The [pre-migration controls](https://github.com/e-wrks/cod-seed/tree/ca2269d679401abfe8ff8fd4bc40800d2060ae88/workloads/level-3/declarative) keep the former library spelling. The earlier measurements below refer to their pinned revisions.

The configured [manifest](Manifest.cod) builds a reusable Boolean action with
the Boolean factory. [Add copy](copy.diff) for the five-rule example,
then [reorder](reorder.diff) the final alternatives. Both reference spellings
produce the same name and target spans. They have separate recognition rules.
The [drivers](drivers.diff) run the action after the factory returns, twice
with separate parsing and output regions. Only a terminated declaration
publishes its winning draft.

The [adapter](Alternatives.cod) uses `attempt` for the first branch of
this cut-free comparison. Each following branch uses `ordered_choice`
with the saved failure and retry hints. A true stop bit can represent a
successful false grammar value. [Branches](Branches.cod) compares the
two groupings and re-enters the grammar with independent state.

On `frame dispatch ?` the two frame rules contribute `=` and `[` at
byte 15. The reference reports only `=`. Both recover the copy on
the next line with span [17,42). [Grouping](Grouping.hs) isolates
the difference on two bytes.

Two other implementations apply over the copy edit. The [static](static.diff)
variant constructs a nested type literal and checks the complete order against
a closed realization. The [mixed](mixed.diff) variant checks two literal
positions alongside three configured receivers. **Both repeat the order in
executable code.** With [the frame before the copy](order.manifest), swapping
only two leaves fails type checking. Changing the signature to agree restores
the original result. The parser changes only when the executable actions also
swap. In Megaparsec the one grammar edit suffices.

## Reproduce

Use the normal Linux root build, GHC with megaparsec 9.8.3 and
parser-combinators 1.3.0, and the paired examples at
[cod-effects 3194180](https://github.com/e-wrks/cod-effects/tree/3194180/papers/examples).
From the cod-seed root, with a sibling cod-effects checkout, run

```sh
tmp=$(mktemp -d)
git -C ../cod-effects archive 3194180 papers/examples/dependent-rules papers/examples/grammar-authoring | tar -xC "$tmp"
examples=$tmp/papers/examples
d=workloads/level-3/declarative
bash "$d/check.sh" "$examples/dependent-rules" build/bin/cod-booter
bash "$d/check.sh" "$examples/dependent-rules" build/checked/bin/cod-booter
bash "$d/check.sh" "$examples/dependent-rules" build/bin/cod-booter --extra
bash "$d/check.sh" "$examples/dependent-rules" build/checked/bin/cod-booter --extra
bash "$d/check.sh" "$examples/dependent-rules" build/bin/cod-booter --counts
bash "$d/lists.sh" "$examples/grammar-authoring"
```

The scripts extract older controls from Git and translate their clauses in
private copies. The list control compares strict and mixed recursive policies
on the pinned public expression reader. The manifest script compares the
probe observations, changed files, trivia, diagnostic groupings and the
order edit. It checks [mapping and dependent length](Payload.cod), reentry,
Boolean action behavior and several reduced compiler limits separately.

Storage rows contain region, pointer bits, root extent, reservation calls,
requested bytes, used bytes at release and capacity. G holds grammar, N
holds output and P holds the session. The observer checks the acquisition
and release order of this driver. Whole object sizes and defined text symbol
counts include drivers and providers present in the emitted object.
These are comparison workloads for [cod-effects #10](https://github.com/e-wrks/cod-effects/issues/10).

## What an author still writes

The Boolean expression lives in `choose`. The caller creates the configured
receivers, borrows a Plan and supplies live inputs. This hides the rejection
exit from the expression. The workload still needs a two-owner Reader view,
a symbol installation, a result kind, separate parser adapters and one set of
drafts per declaration. Each adapter converts its outcome to the private stop
bit. The publication code transfers 18 scalar fields across the three result
shapes. An unsuccessful declaration can leave drafts and diagnostics in P
until the run closes. N holds three reusable result slots. The driver emits
each observation as it goes and checks the slots after P closes.

[Payload](Payload.cod) presents both operands under Counting, which extends Ordinary and includes only the context. Each method handles its own rejection. The caller uses `count >>= body` and `counted <&> is_empty`.
The two active limits are 3 and 65535. The first payload in `2 : x` includes
the space after the colon. On an oversized count the body action checks
the outcome and skips reading. A short payload leaves the previous span
intact. The pure mapper still receives a placeholder on failure. The caller
checks success before publishing. A general parser map would have to suppress
a user action on failure. [Moving rejection outside both actions](trials/outer.diff)
stopped at the generic interface check at f4a54cc.

The [callback transfer comparison](../../level-2/callback-transfers/README.md)
keeps the imported mapper and the private colon helper. A single binding
around invocation now prevents both failure cases from entering the mapper.
The [outer-handler edit](trials/outer.diff) includes both symbols in Counting. The inline call to `expect` still stops at 36:5. Restoring only the colon helper runs all five rows with the local mapper.

[The recursive reader](Recursive.cod) reuses the alternative adapter.
Each nested call borrows the live session, installs its own level, creates
a fresh pair of actions and restores the caller on return. It is ordinary
recursion. The grammar still handles comma policy and continuation explicitly.
[The Megaparsec version](Recursive.hs) chooses between `sepBy` and `sepEndBy`.
Both agree on success and the end or error offset for all 19 expression
columns under both policies. These columns use lowercase names, parentheses
and commas, with one malformed operand. The separate full expression control
in [lists.sh](lists.sh) compares trees, spans, labels, errors and later
recovery. It published 3 of 19 strict and 9 of 19 mixed, with all 25 original
cost observations preserved under each policy.

[Lexical placement](lexical.diff) forwards the actual destination through
`checked_policy`. It uses a private override for the sample limit 3 and
returns the requested policy for use by the frame reader after both factory
calls finish. The retained composite itself lives in G. The same composite
parses the same input in two independent sessions. These are distinct
lifetime checks.

## Cost of the edits

The `--counts` report counts nonblank lines, including comments and imports.
It compares exact lines in the compiled files with Python SequenceMatcher
and its automatic junk heuristic disabled. The Haskell column includes its
observation harness. CoD splits out the support and drivers below.

| Complete file | Two limits | Add copy | Move copy after route |
| --- | ---: | ---: | ---: |
| Megaparsec Reference.hs | 313 | 320 (+8/−1) | 320 (+1/−1) |
| Procedural Manifest.cod | 90 | 104 (+16/−2) | 104 (+4/−4) |
| Configured Manifest.cod | 158 | 175 (+18/−1) | 175 (+1/−1) |

The copy variant has the following additional costs. The first three rows
are included in the compiler inputs for both drivers.

| Supporting files | Procedural | Configured |
| --- | ---: | ---: |
| InlineFrame, FrameReference, Route | 59 + 25 + 27 | 90 + 25 + 27 |
| ManifestTokens | 50 | 40 |
| Reject, Alternatives | 0 | 72 + 63 |
| Edits, Observe | 140 + 135 | 149 + 143 |

Over the configured copy file, mixed changes two lines, static adds twelve
and removes six, and lexical adds nine and removes one. Extra tests are
separate. Map and Payload cost 1 and 72 lines, Booleans and Branches 18 and
118, Grouping 23. The recursive pair takes 102 CoD and 24 Haskell lines,
excluding calls generated from the shared expressions. These counts describe
this implementation and its workarounds. They do not measure readability.

## Observed storage and code

Both installed 312ce79 booters produced the same measurements on Linux for
the 21-row copy input. Object bytes and text symbols cover the whole Edits
client before linking. They include different driver code between procedural
and retained variants. Compare the last three rows with configured to hold
the driver fixed.

| Copy variant | G requests / bytes | P64 requests / bytes | Object bytes | Text symbols |
| --- | ---: | ---: | ---: | ---: |
| Procedural | 3 / 10 | 190 / 5,408 | 942,512 | 277 |
| Configured | 13 / 180 | 281 / 9,776 | 1,036,200 | 317 |
| Mixed | 13 / 180 | 281 / 9,776 | 1,036,272 | 317 |
| Static, closed | 13 / 180 | 281 / 9,776 | 1,037,000 | 318 |
| Forwarded policy | 13 / 180 | 281 / 9,776 | 1,039,520 | 319 |

The configured case used 224 bytes at release in G32. Per parse the used
counts were 8,528 in P32 and 10,024 in P64, each with 12,288 capacity.
N reserved 144 bytes in three calls, using 176 or 184 bytes respectively.
The procedural P64 control used 5,656 bytes with 8,192 capacity. Moving
copy after route took P64 to 291 requests for 10,043 bytes in the retained
reader. Object size stayed fixed. The closed static trial adds one text
symbol over configured. There is no general binary specialization running
here from which to infer a cost per instantiation. No speed, stack bound
or optimized build comparison follows from these counts.

## Compiler boundaries and rejected trials

The contracts are [v0.4.0 Monad, Operation families](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#operation-families)
and the working [type literals](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Source.md#type-literals)
and [forwarded lexical placement](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Calls.md#forwarded-lexical-placement).
The [design sketch](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/design/ParserCombinatorLibSupport.md#declarative-composition-with-type-literals)
needs three further steps for reusable typed choice.

1. The [unbounded operator](trials/Unbound.cod) stops at import.
   Support extending the selected monad family with the same origin,
   fixity and normal overload checks, preserving the Boolean operations.
   [Booleans](Booleans.cod) prints 0, 1, 1. A [different action result](trials/Mismatch.cod)
   rejects at the combination.
2. [The bounded sketch](trials/Overload.cod) stops reading an applied
   abstract parent. The limited [binary witness checker](../../../booter/cod/semantics/NameResolution.cod)
   takes exactly two unbounded type clauses. A typed library would also
   need a rule declaration for the intermediate composite, evidence
   for a unique common result and rejection of incompatible results.
   The attempted sketch reaches the reader before any such proof.
3. [Leaf](trials/Leaf.cod) invokes a type-qualified function through a
   bounded literal and prints 11 then 29. [Dispatch](trials/Dispatch.cod)
   cannot infer and use those bounded children from a composite literal.
   A reusable implementation must project the ordered children and invoke
   their checked implementations with the live parser context, preserving
   effects and grouping. [Terms](trials/Terms.cod) proves only that an
   exact nested type can reach a closed consumer.

Other controls on the same installation are retained for comparison.

* [Direct](trials/Direct.cod) stops at invocation. [Named](trials/Named.cod)
  returns 2 through intermediate actions. Returning the five-way action
  from the real manifest factory works. [Local action receivers](trials/Lexical.cod)
  hit another operand limit. [Regional literal factories](trials/factory.diff)
  passed the hosted probes but failed standalone checking at the first factory.
* [Adjacent](trials/Adjacent.cod) prints 1, 1 on both booters where
  0, 1, 1 is required. The trial stores byte policies in full words and
  narrows them at use. The Plan wraps the action so a synchronous supplier
  captures its holder. Direct action capture and subword reads remain
  independent compiler follow-ups. The wrong output is not an expectation
  in the acceptance script.
* [A discarded library edit](trials/choice.diff) duplicated rollback and
  retry logic in the existing choice module. This source comparison was
  left out of the installation. The active adapter exchanges the checkpoint
  and invokes the public ordered choice instead.
