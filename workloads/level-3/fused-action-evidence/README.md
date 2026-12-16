# Fused action evidence

The same imported [Alternative](Alternative.cod) now runs the five-way
manifest choice and both groupings of a three-leaf parser in native CoD.
The binding can supply an operation from either input. Concrete family-only
annotations consistently forget the stronger operation in this trial.
Saved actions kept their two meanings when another build reordered the
declarations. The public compiler and library remain at 1259b0c.

This private experiment builds on [54bf281](../generic-action-architecture/README.md).
The ordinary controls use v0.4.0 [Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage),
[Modules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#public-selectors)
and [Regions](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#same-branch-direct-tags-in-the-booter).
The drafts [#72](https://github.com/e-wrks/cod-lang/blob/311679a/spec/Calls.md#proposed-capability-contracts-for-actions),
[#74](https://github.com/e-wrks/cod-lang/blob/26327f8/design/CapabilitySelection.md#selection-with-a-single-computation-family),
[#28](https://github.com/e-wrks/cod-effects/blob/4f5aa8e/papers/EffectfulLambda.md)
and [#29](https://github.com/e-wrks/cod-effects/blob/5ec44c2/papers/OsOP.md)
remain proposals. The treatment of explicit weakening is for review.

## Replay

Use the root SDK, the 1259b0c build, a free private build slot and an unused
scratch path. Make Megaparsec 9.8.3 visible to GHC. Run from the seed root.
The patches change only the archived sources. All builds compare the
generated C providers byte for byte with the installed build.

```bash
set -euo pipefail
ulimit -s 65536
f=workloads/level-3/fused-action-evidence
out=/ws/EvtWorks/cod-stages/fused-replay
mkdir "$out" "$out/effects"
export TMPDIR="$out"
git -C ../cod-effects archive 06e46989e8e5bf4ede2e4d5331b23ecc9227aa6b \
    applications/monad papers/examples | tar -xC "$out/effects"
bash "$f/build.sh" "$out/control"
tool=$out/control/bin/cod-booter
# Run the focused comparison on the default build.
bash "$f/tags.sh" "$tool"
bash "$f/checkpoint.sh" "$tool"
bash workloads/level-2/callback-transfers/check.sh "$tool"
python3 -B workloads/level-3/generic-action-architecture/rank.py "$tool"
python3 -B workloads/level-3/generic-action-architecture/check.py "$tool"
patch --batch --fuzz=0 -o "$out/participants.py" \
    workloads/level-3/generic-action-architecture/check.py < "$f/participants.diff"
python3 -B "$out/participants.py" "$tool"
patch --batch --fuzz=0 -o "$out/application.sh" \
    workloads/level-3/native-action-bind/grammar.sh < "$f/application.diff"
bash "$out/application.sh" "$out/effects/papers/examples" "$tool"

# Optional historical cost comparison. Build these sequentially.
TAG_ACTIVATIONS=1 bash "$f/build.sh" "$out/extra"
bash "$f/verify.sh" "$out/extra/bin/cod-booter" "$out/effects"
bash "$f/seed.sh" "$out/translator"
seed=$out/translator/bin/cod-seed
TAG_ACTIVATIONS=1 bash "$f/build.sh" "$out/paired" "$seed"
tool=$out/paired/bin/cod-booter
bash "$f/tags.sh" "$tool" "$seed"
bash "$f/tags.sh" "$tool"
bash "$f/checkpoint.sh" "$tool"
bash workloads/level-2/callback-transfers/check.sh "$tool"
python3 -B "$out/participants.py" "$tool"
bash "$out/application.sh" "$out/effects/papers/examples" "$tool"
```

[verify.sh](verify.sh) includes the full earlier replay. Its old negative
cases remain useful profile observations. The paired replay above targets
the new paths. All builds are seed translations of the private booter. No
self-hosted release was built. Use a new output directory for each replay.

## One prepared program

In `FamilyOnly0` the observable sequence is **17, 43, 17**. A producer made
a choice returning 17. Its family-only result kept that invocation.
A new choice on the saved value and 43 used the receiving site's selected
right operation. Reversing those two operands gave 17, 17, 17. The saved
call stayed fixed in both programs.

| Stage | Checked fact and consumer |
| --- | --- |
| Selection and publication | Module identities, public selectors, aliases, source versus receiving interpretation, private entries and lawful extensions determine the available declarations. Keep the originating head and full arguments. A named parent alone provides no operation. |
| Generic demand | `select_knowhow_requirement` resolves the selected interpretation. For an absent or unique implementation the checker visits every participating actual's explicit proof, checking the defining head and substituted terms. A different applicable proof conflicts. A prior ambiguity stays ambiguous. |
| Direct demand | Ordinary name resolution must first supply the operator. The checker uses its fulfilled operation identity and the family's argument, checking all participants against that selection. An explicit proof can supply a missing implementation. It grants neither a bare name nor an active symbol. |
| Completion and emission | The selected declaration, result, checked needs, owner and captures feed the pair and its closed body plan. Lowering consumes the recorded entry and field offsets. The command units populate one executable image. No per-module world or runtime selection by result value travels with the action. |

The [participant comparison](participants.diff) extends the 22 review
observations to 54 programs, each checked in declaration, provider and
hosted modes. The old checker consulted only the first participant for a
missing proof and copied a stronger proof through a written local.

| Prepared evidence | prefer(promised 17, plain 43) | prefer(plain 43, promised 17) |
| --- | ---: | ---: |
| Choose the first operand | 17 | 43 |
| Choose the last operand | 43 | 17 |

Inference and nested `keep` carry the promise through another composition.
A concrete `with Family` local, field, formal or result keeps the invocation
but drops that proof. Without another source the fresh demand fails. With
the opposite operation selected at the demand it uses that operation.
An explicitly stronger incompatible slot fails even unused. Two conflicting
participants fail in either order. A renamed source re-export agrees with
the original. Preparing arguments prints 17, 43, 10, 17 before the result.
A bounds departure at the first written argument gives 17, 43, 10, 71 and
skips the second preparation.

This audit covers the executable scalar profile in [compiler.patch](compiler.patch).
The earlier 103 action, 17 ranking, 50 historical and 51 neighboring cases
keep aliases, independent homonyms, equivalent views, actual overrides,
missing supply, movement and warm-up orders in view. The 78 qualified
continuation checks separately exercise written precedence and privacy.
The broader world audit remains open. In particular the receiving import
of the generic helper and an `export import` of the selected factory still
hit import-profile limits. The source-preserving façade works. The trial
carries one matching unary head at a time. It does not serialize arbitrary
conformance dictionaries or establish a general multi-head rule.

## The storage boundary

The graph write is decisive. Only tags may identify executable behavior
inside a DCG node, whether the graph has lexical or regional ownership.
A lexical variable can live outside any graph. The default experiment
keeps the ordinary activation representation and the original LLVM command
builder. The following distinctions matter even when the values originate
in the same procedure.

| Caller or path | Location and rule |
| --- | --- |
| CheckPredicateArguments and CostTokens.continuation | The selected function passes through the result and argument words. The LLVM builder's ordinary `cod_llvm_slot` uses an entry-block alloca. No graph node receives this function holder. Native entries in these slots are permissible. The callers give 1, 0, 0, 1 and 1, 1 respectively. |
| Synchronous supplier and successor | `supplied_descriptor` uses `allocate_words` for the activation, including return destinations and captured data. An installed or forwarded supplier stays live under the same lifetime rules. A native bridge calls it in scope. The successor parameter of the qualified wrapper is another call-frame word. |
| Delayed cleanup | The seed's registration chain belongs to the live drain. Stack storage or a repeated-registration allocation does not make the cleanup record a graph node. Those entries may remain native there. |
| Materialized action | The source binding can point at a temporary descriptor. `snapshot_action_selection` fills it with a receiver locator and an operation tag. The actual controller is separate. `store_action_field` writes a width-specific graph edge and the tag at its own offset. Initialization, rebind and the two fields of a composed action use the represented selection. The owner and executable table addresses never become the behavior field. |
| Forwarding and reload | `select` returns the prepared action and `assign` installs it into the two graph slots in [Desk](Desk.cod). Two lowering paths formerly used the image ordinal even with a qualified authored entry. Preserve its project selection when snapshotting the argument or result. A private intermediate build without this correction failed publication at both widths. The durable reader rejects ordinals. |

For an action created for RAM alone the image ordinal still identifies a
checked invocation. A graph read reconstructs the selection from the stored
edge and tag. The native target is resolved by the executable at invocation.
The compiler's operation proof has no native witness pointer in the graph.
The ordinary callable-holder restrictions in Calls still apply.

[placement.sh](placement.sh) separates an actual regional slot (17 after
replacement) from a request to put that generic slot in a lexical graph.
The latter stops at generic constructor placement. Dropping the slot leaves
the earlier owner check on `source(a,false)` at code 5. Both limits reproduce
in all three modes. The lexical array tests exercise backing and offers,
not an action field in a lexical graph. This leaves the generic lexical
slot unverified. No nongraph variable is counted as a successful graph test.

### Direct tags and durable interpretation

[saved.py](saved.py) links independent programs in different project
directories, with the same package URL and stable branch. It compares the
image bytes before and after reading. At each owner width the 827-byte
image has two receivers containing the identical words 17 and 43. Their
two authored call entries read different fields. The direct tags were
`0xdae597dc6fddbc80` and `0xa5b183577cab8779`. Both readers printed
17, 43, 41, including after reversing declarations, renaming imports and
adding an unrelated receiver. These are distinct nominal interpretations.
The separate participant test exercises the same invocation with different
composition proofs. The experiment does not persist those proofs.

The key uses the defining project, branch, declaration, callable contract
and checked layout, including field names and their offsets. Removing an
entry, swapping same-width fields, changing branch, inserting an unknown
tag or substituting the RAM ordinal 1 at the second slot each produced 92
before the first action could run. The independent projected
[saved report](../../level-2/saved-report-actions/__main__.cod) images had
1,323 bytes each and kept 11, 3, 12, 13, 14, 4, 41 across the alias and
declaration edits. Dropping a required projection gave 92.
[collision.c](collision.c) presents two different meanings with the same
post-hash tag to the real image builder. It rejects the conflict before
execution. This tests collision handling without claiming a natural hash
collision or any general compatibility check on changes to method logic.

[image.c](image.c) is a separate model with two executable builds and
256 occurrences. Each row carries one data locator and a tag (16 bytes on
this host). The direct file used 4,096 bytes. Indexing through two stable
keys used 4,112 bytes and a 16-byte prepared table in the executable.
A deliberately linear resolver in the model made 640 comparisons on open
and 640 on invocation for the direct file. Resolving two keys once cost
five comparisons, then 256 indexed loads. The real booter emits its own
direct dispatch. These counts say nothing about its timing. No DBMR format
change, production table or cross-branch migration is proposed.

### Optional comparison outside the graph

Before the storage boundary was clarified, [activation.patch](activation.patch)
and [seed.patch](seed.patch) also replaced native entries in ordinary
activation storage. These changes are opt-in and unnecessary for the DCG
rule. Each assigned a nonzero compact tag and loaded an entry from an
image-private pointer array just before a call. They introduce an indirect
load, keep one word per value and add a null row plus a pointer per selected
entry. The function pair used a 24-byte array on this host. The private
seed's translation of the booter used 33 pointers including the null row.

[tags.sh](tags.sh) checks the actual C callback bridge, including the
word-zero reader, plus nested lexical-array and regional offers, movement,
refusal and outward cleanup at both widths. The original native-here command
hits earlier booter limits on void observers and two offers. The reduced
one-offer booter call exits with 41. [seed.sh](seed.sh) keeps both offers
and all four calls through a C entry with [an observer](offers.c) checking
19, 0, 127, both destructions and the final 41. The seed predicate mask was
9 and [the delayed handler](Handler.cod) gave 41. Both lexical widths were
checked for these representation comparisons. The callback transfer control
sampled a 320-byte span at 22 and 2,000,002 entries on both outcomes.

## One binary operator on the real grammar

[Prepare](application.diff) selects the canonical operator from
[monad](../native-action-bind/native/Monad.cod) and its implementation
from [Alternative](Alternative.cod). It builds the following action once
in the grammar owner G, stores it back into the fresh first Plan and
passes the Plan to the existing consumer.

```cod
action rule = note.read <|> frame.read <|> reference.read <|> copy.read <|> route.read;
note.read = rule
```

Each binary step reserves one receiver holding two 16-byte selections.
The generic call operator delegates to an ordinary CoD procedure selected
at its definition. The compiler records the helper's defining identity and
the two actual field selections in written order, checks them against the
specialized action contract and emits the checked call with the borrowed
owner. Changing the provider alone to pass right then left produces 7
in one visit on the three-leaf test. A wrong helper result and an extra
incoming need both reject in all modes.

[Checkpoint](Checkpoint.cod) runs pcl's `ordered_choice` afresh on each
invocation. The left action executes once. Only empty failure enters the
other action. The session holds the outcome and failure details separately
from the scalar answer. No policy dispatch uses the answer type. A provider
build supplies a checked helper for its actual invocation shape and context.
[Run](group/Run.cod), [Leaves](group/Leaves.cod) and the
[Boolean edit](group/false.diff) exercise the identical generic operator
source with integer and Boolean helpers. This is source reuse across
specializations in separate builds. It does not show both scalar adapters
coexisting in one provider.

* On `ab`, p attempts `ab` then `!`, q expects `m`, r accepts `a` then
  expects `r`. Left association reports only r at 1. Right association
  retains only ! at 2. Both commit at cursor 1 in three visits.
  Combining two completed pairs reports r at 1 in four visits.
* Empty and consumed successful false both stop. Zero also stops. After a
  rewound miss the next parser returns 7. The empty success retains the
  expected m hint. Three empty failures stay empty.
* A nested invocation starts another session, cleans up and restores the
  outer run. A bounds departure in the first action visits only that
  leaf, runs two cleanups and leaves 41 pending for the caller.
* The limits, copy and reorder edits each run 15 hosted probes. The
  linked reader repeats the 15 then 21 change rows and eight trivia rows
  in fresh sessions at both scratch widths. The copy and reorder runs
  also check grouping and order. On `frame dispatch ?` only = remains
  at 15, followed by the recovered alias [17,42). Reversing the two frame
  arms loses the inline frame and diagnoses = at 12. Reducing the configured
  maximum to 3 produces the reference length failure at 14.

The [driver edit](application.diff) applies to the complete
[earlier grammar script](../native-action-bind/grammar.sh). It materializes
the edited sources, preserving the single written expression and the existing
dependent counts, rollback, hints, publication and recovery. CoD selects
each operation. Megaparsec 9.8.3 compiles the matched grammar edits.
The earlier non-generic implementations also ran independently.

### Application and support costs

Nonblank lines in the compared files exclude common drivers, domain modules
and pcl itself. The previous variants use the boundaries in the
[prior comparison](../generic-action-architecture/README.md#storage-and-dispatch).
For the generic copy edit, the application pays for 191 lines of leaves
and 17 of Prepare. Separate out the ten-line context adapter in Leaves.
The shared files add 17 lines for the implementation, one for the family
and 14 for the two-head vocabulary and fixities. Seven of those 14 serve
Alternative. The two drivers also each split one import into two. The
Haskell totals include their own driver and helpers.

| Copy run | Application leaves with keep | Imported concrete choice | Imported generic choice |
| --- | ---: | ---: | ---: |
| Application lines in compared files | 194 | 15 | 208 |
| Support lines there, including keep or adapter | 26 | 215 | 42 |
| G allocations / requested bytes | 13 / 166 | 17 / 230 | 17 / 230 |
| P at 32 | 260 / 7200 | 260 / 7200 | 260 / 7200 |
| P at 64 | 260 / 8600 | 260 / 8600 | 260 / 8600 |
| Surviving N | 3 / 144 | 3 / 144 | 3 / 144 |
| Object bytes with optional activation tags | 1,007,064 | 1,017,432 | 1,018,640 |

The default generic object measured 1,015,760 bytes. Absolute paths can
change object sizes. The count comparison uses one host and makes no
timing claim. Four extra Plan holders cost 64 requested bytes in G
compared with the direct application. The limits edit used 14 G requests
and 181 bytes. Reorder kept the copy storage in G but increased P to
270 requests and 7,379 or 8,867 bytes. The application needs allocation
authority in G at preparation, readonly source, per-run scratch for
checkpoints and drafts, and separate surviving output storage.

Adding Copy changed Leaves by +15/−2 and Prepare by +4/−4. Reordering
changed one expression and left Leaves byte-identical. The Haskell
reference counted 313, 320 and 320 lines. No new leaf-pair overload or
compiler-generated parser state machine was needed.

### Limits for review

* The generic body profile recognizes the checked two-field delegation
  through a direct source selection. The adapter accepts two closed,
  homogeneous niladic actions in the borrowed owner with a built-in scalar
  answer. Its incoming symbols must already be covered. This gives a real
  checkpoint without admitting arbitrary generic branches, overloaded
  adapters, mixed result contracts or a helper introducing new checked
  failures. A generic branch alone remains a profile stop. Generalizing
  would require ordinary typed generic control flow and effect checking.
* The provider depends on the application's checkpoint export and the
  trial assembles these files under a private monad root. The invocation
  needs are explicit. Combining `with Parsing` and `from` at the Plan
  field still stops during intake. The represented field uses the earlier
  `on Parsing from (...)` spelling. The separate ref Plan result limit
  remains. This comparison does not establish a final package or syntax.
* The default build uses the same translated CoD driver object as the
  optional booter comparison, after checking identical CoD sources and
  relinking with the original command builder. The replay instructions
  rebuild it from scratch. The optional paired comparison also regenerated
  the driver with the changed seed. The original installations and both
  runtime archives retained their pre-trial hashes.
