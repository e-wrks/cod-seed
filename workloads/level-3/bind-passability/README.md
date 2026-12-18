# One Ordinary implementation for a view and a value

**Private result from [46d2c6f](../joined-cap/README.md).** The adapted local `twice`, imported `twice` and local `scoreAndScale` all run the two real imported binds and print **1150 then 750**. The same program calls both local helpers in either order on fresh fixtures. There is one implementation of `Monad[Ordinary]`. The compiler checks two instantiations and uses the existing native invocation paths. The proposal's existential syntax and general passability remain open.

This tests [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7842338514), the [one-Monad decision](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7841770330) and [draft #72 at dc86a2e, Calls § Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/dc86a2ea51a29f21f511ec8969068680b7b6f226/spec/Calls.md#passability-at-an-action-parameter). The ordinary reception controls follow [v0.4.0 Results and cleanup § Lexical record results](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#lexical-record-results).

## Where the inputs stop

[Twice.cod](Twice.cod) preserves the [single parameter test](https://github.com/e-wrks/cod-lang/blob/dc86a2ea51a29f21f511ec8969068680b7b6f226/design/ActionReceiverConstraints.md#the-single-parameter-test). [Concrete.cod](Concrete.cod) substitutes the draft's scoreAndScale declaration and call. Both installed drivers stop at 11:37 on the newer introducer. The previous private driver and this trial both stop at 27:5 on ∃ in Twice and 1:17 selecting Ordinary in Concrete. Splitting the import and supplying receiver parents exposes the next Concrete limit at 30:16 with `cap M`. Replacing only the existential clauses with the private markers in that adapted Twice leaves a read failure at 31:21 on the view binders.

| Complete staged profile | First bind | UInt64 to scale | Both binds in one expression |
| --- | --- | --- | --- |
| Prior value signature | Rejects at 36:21 | 20 twice | Rejects at 36:22 |
| [Earlier view-only signature](../view-bind/README.md) | 115 then 75 | Unsupported at 41:21 | Unsupported at 36:21 |
| Private encoding on previous compiler | Implementation agreement fails at Ordinary 11:18 | Same | Same |
| Private encoding with [compiler.patch](compiler.patch) | 115 then 75 | 20 twice | 1150 then 750 |

The first two profiles give the same results on the new driver. Naming the intermediate bound action cannot rescue either losing profile. A separately compiled view-only provider and a value-only provider never participate in the same run.

## How the two arguments travel

[clients.py](clients.py) assembles complete sources before each command. It splits the operator import from Ordinary and Monad, adds three Ordinary parent declarations and uses the earlier unkinded parameters. The concrete helper retains its written Hit, readonly view, UInt64, shared owner and two grouped operations. The generic helper keeps the three action parameters, effect variables and Monad constraint. Its two private obligations use the already readable `val const` combination on the respective input slots. This convention is confined to the trial. It replaces the two ∃ clauses and adds no caller argument. There is no preprocessing in either compiler.

The library uses the [existing requirement](../native-action-bind/native/Monad.cod), [receiver and implementation](../generic-action-architecture/native/Ordinary.cod) and [imported helper](../native-action-bind/native/Twice.cod) with ∀ declarations. The requirement, implementing method and stored Bound.next input each need one marker. The imported helper has two and groups the first application explicitly. The provider still constructs Bound with two selected actions and invokes `self.next(self.first())`. Spelling the body with an explicit `view a:A := self.first()` instead stops at Ordinary 8:12. The implicit native destination works for this pair.

* Preparation retains one extra UInt64 index into the actual unary signature before closing a local view. The public slot, checked receiver method, nominal identity, owner, access and result must agree. This profile admits a present three-word fixed-owner lexical result to its readonly view formal, or UInt64 to a default or explicit value formal. An unknown input, wider layout or writable request gets no such proof.
* Each use checks its own continuation and the producer's result against the same method-local parameter. A private mode on the substitution distinguishes the three admitted conventions in member lookup. The type and owner checks remain in force. The marked receiver body must consume the checked convention. The receiver plan uses the existing three-word lexical destination or scalar path. No extra runtime field, lookup or witness allocation is required here.
* Changing only the requirement or implementation loses agreement at 11:18. Changing only Bound.next fails body proof at 37:21. Fixing either helper argument to the wrong mode also rejects the unread composition. Separate controls establish that the four mismatched actuals can be bound on their own. The call rejects a different nominal view with identical fields, a different actual owner, a mutable view or an Int64 input. Both standalone modes retain the later independent return error with status 8 and emit no provider. Hosting stops at the original error.
* Changing both producer and inspector to the same second nominal type works for both generic clients. The typed helper still requires Hit. Neither the expression nor the checker infers permission to write through the readonly root. Nullable and null inputs fail before the required root can be delivered.

## What ran

Cleanup writes 5 through the selected target, changes the reader's selection and replaces its saved number with 7. The first receipt keeps 1 and the original spare target. Its identity bonus is 100 even when both trees have the same past. The next receipt keeps 7 and selects the other tree. Moving just the inspector's comparison target changes the answers to 150 and 1750. Reading a different target at the return site gives 120 and 750.

[visit.c](visit.c) observes native entries with a C scalar call whose reply is discarded. No child gets a print supply. Marker 1 follows construction, 10 and 11 mark reader entry and cleanup, 20 and 30 mark inspection and scaling. All three helper arrangements give only 1 when unused and `1 10 11 20 30 10 11 20 30` on two calls. An out-of-bounds read in cleanup gives only `1 10 11`. The handler prints 91 and the pending answer stays 41. The uninstrumented programs also run hosted.

The bound receiver survives a forced move before invocation. A first receipt retained through a second bound call and a move reads 1190 after writing 9 to the spare, while the second call gave 750. Two uncomposed receipts read in reverse agree. A tree with a nullable next edge supports returning item.root, observing movement and reading 9 after the write. A loan of item.saved fails at the return. These are separate lifetime tests outside the generic result.

[Ordinary controls](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7842277702) retain the extra selected argument and stored numeric tag in [Direct](Direct.cod), [Reverse](Reverse.cod) and [Failure](Failure.cod). Raising that tag changes the retained answer to 1290. The mixed program compares actual targets. [Cell](Cell.cod) gives 17, 42, 17, 51. Discarding an unused reception changes 0, 42 to 0, 17. Incrementing in cleanup distinguishes one reception at 17, 18 from replay at 17, 19. [Observation](Observation.cod) still stops only in hosting at 6:32.

[Counter](Counter.cod) preserves the [two 42s](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7841897617). The original loan gives 42, 41, 42, 42. Copying instead gives 42, 41, 42, 41. A deferred write gives 50, 49, 50, 50. The readonly result works by value and rejects the writable argument even in an untaken branch. [Loan](Loan.cod) stops at 6:6 even with just the producer. A scalar producer with the writable input instead stops at 19:5. The generic provider has no demonstrated writable-reference path.

**Separate relocation failure.** The all-bits Tree shape stops at 28:12 returning item.root directly. A loan relay gets through hosting without growth but fails standalone. [Projection.cod](Projection.cod) reduces this to one field, one ordinary relay and no action or bind. Both private drivers reject at 12:21 in checking and provider generation. Hosting reads 9 without growth and exits 139 with growth. Removing the relay or adding a nullable next edge to Tree gives 9 across growth in all modes. Replay records the two host failures separately. This limits any claim about returning a projected loan beyond its receipt.

## Costs

[observe.py](observe.py) measures full default-width client objects and reservation requests. The unmarked baseline uses three records and the ordinary adaptation. The mixed versions also allocate the inspector, scaler and two Bound receivers. The difference includes those fixture edits.

| Caller | Client lines | Object .text bytes | Requests | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Direct | 34 | 7,747 | 3 | 48 |
| Grouped operators inline | 40 | 12,051 | 7 | 101 |
| Imported twice | 41 | 11,923 | 7 | 101 |
| Local twice | 48 | 11,923 | 7 | 101 |
| Local scoreAndScale | 47 | 11,923 | 7 | 101 |
| Both local helpers on fresh fixtures | 70 | 18,451 | 14 | 202 |

The library files add 15 lines for the vocabulary, including its unused Alternative, and 16 for Ordinary. The imported helper is nine lines. Local twice changes seven original lines and adds one import line. Local scoreAndScale changes five and adds one. No leaf-specific adapter runs. The private patch changes five checker files with 98 additions and 12 deletions. Driver object .text grew by 53,984 bytes. These counts exclude path strings in read-only data.

The same UInt64 input and result types feed two scales using ordinary or explicit val formals. Changing only the second convention retains 200, 21, 200 in both orders and 11 reservations for 174 bytes. The explicit pair has one additional 815-byte procedure and 15,411 bytes of text versus 14,579. This measures specialization separation for two value spellings. The writable loan distinction remains ordinary evidence only.

## Replay

Use an empty directory on the serial bootstrap lane with the preserved 1259b0c installation, its matching libraries, the pinned SDK and local Git history. From the repository root run

```sh
trial=$(mktemp -d /ws/EvtWorks/cod-stages/bind-passability.XXXXXXXX)
bash workloads/level-3/bind-passability/prepare.sh "$trial"
bash workloads/level-3/bind-passability/replay.sh "$trial"
```

[baseline.sh](baseline.sh) snapshots the installation before preparing the previous cumulative sources. [prepare.sh](prepare.sh) builds the private trial with the same seed. Each staged library gets its own directory and a hard link to its private driver. [verify.py](verify.py) submits the same source to declaration checking, provider generation and hosting. It requires empty provider directories on rejection. The first printed directory retains complete programs, diagnostics and results. The second retains the linked observations. Core dumps are disabled for the known hosting failure.

The run recorded 214 logs in each mode, **642 commands** across 72 ordinary and draft cases, 41 profile comparisons and 101 client cases. There were 362 accepted outcomes, 278 rejections and the two separate host failures above. The 25 additional links include eight observed large moves across 32-bit and 64-bit regional layouts. All 50 installation hashes matched. No compiler, syntax or library change is installed.
