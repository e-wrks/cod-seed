# Invocation owners and selected operations

Private first-stage experiment from [75424c6](../action-syntax-and-pcl/README.md).
The native [reader](invocation/Forward.cod) passes through one imported
`keep` twice before either parse session exists. Its result borrows from the
source and tree owners of the particular call. [Independent](invocation/Independent.cod)
uses the same receiver twice and closes each scratch region before examining
the corresponding result. The two sources then read 71 and 52 and the two
trees read 43 and 1.

**The unresolved boundary is storage and composition of the open invocation
contract.** A local action with this contract works. The imported relay can
transport it. The current field representation and the library's niladic
choice cannot consume it directly. [Bridge](invocation/Bridge.cod) runs the
complete parser path with an explicit application adapter. This is evidence
for comparing designs. It makes no change to installed tools, public APIs
or adopted syntax.

The baseline is v0.4.0 [Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md)
and [Storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md).
The questions are pinned in [#72, fresh owners and forwarding](https://github.com/e-wrks/cod-lang/blob/91efb1e2382903cf763b96ec26c28a574325d887/design/ActionReceiverConstraints.md#one-grammar-fresh-owners-on-each-call),
[#28, invocation owners](https://github.com/e-wrks/cod-effects/blob/ead65edcfe08786bef805a3379b91bb00ec6418c/papers/EffectfulLambda.md#which-owners-belong-to-an-invocation),
[#74, execution](https://github.com/e-wrks/cod-lang/blob/fd6e1bfa5483095f49229f1f1107fc75354947c9/design/CapabilitySelection.md#which-operation-must-the-image-execute)
and [#29, capabilities at runtime](https://github.com/e-wrks/cod-effects/blob/6c9585598e5f552f8761dd9f3ba3b17f48e0bb64/papers/OsOP.md#how-does-a-capability-reach-execution).
The [graph storage rule](https://github.com/e-wrks/cod-lang/blob/2361ac9/spec/Regions.md#executable-identity-in-graph-nodes)
applies to actual graph nodes, including lexical ones.

## Reproduce

Run from the cod-seed root with the pinned SDK, the existing 1259b0c build
and the private bootstrap slot free. Use GHC with Megaparsec 9.8.3 registered
and a local cod-effects checkout with the example archive. Only the new
directory receives generated artifacts.

```bash
set -euo pipefail
ulimit -s 65536
j=workloads/level-3/action-invocation-and-dispatch
n=workloads/level-3/action-syntax-and-pcl
work=$(mktemp -d /ws/EvtWorks/cod-stages/invocation.XXXXXXXX)
export TMPDIR=$work
mkdir "$work/effects"
git -C ../cod-effects archive 06e46989e8e5bf4ede2e4d5331b23ecc9227aa6b \
    papers/examples | tar -xC "$work/effects"
bash "$j/build.sh" "$work/trial"
tool=$work/trial/build/bin/cod-booter
python3 -B "$j/check.py" "$tool"
python3 -B "$j/effects.py" "$tool"
bash "$j/moves.sh" "$tool"
bash "$j/dispatch/check.sh" "$tool"
python3 -B "$n/check.py" "$work/trial"
python3 -B "$n/participants.py" "$tool"
python3 -B workloads/level-3/generic-action-architecture/rank.py "$tool"
bash "$n/links.sh" "$tool"
bash "$n/grammar.sh" "$work/effects/papers/examples" "$tool"
```

[build.sh](build.sh) assembles the same private sources as 75424c6 and
applies [compiler.patch](compiler.patch). The private seed translates the
booter. Both C provider files must compare byte for byte with the primary
build. Only the experimental booter reads the new invocation forms. No
seed execution of the proposed syntax or self-hosted installation is claimed.

## Which owner supplies a result?

[check.py](check.py) keeps the body, inputs and assertions fixed while
switching between a procedure, a direct receiver call, a typed action, a
concrete regional receiver field and a twice-forwarded selection. The
procedure control keeps the setup and substitutes 1 for the immutable step.
The fixture uses one local view input, up to three owner parameters, one
fixed readonly receiver in G and no receiver type parameters.

| Caller | Observed result |
| --- | --- |
| [Typed](invocation/Typed.cod), [Bool](invocation/Bool.cod) | 41, including a successful false |
| [BoundSpan](invocation/BoundSpan.cod), [BoundWide](invocation/BoundWide.cod) | [7,8) and the three independent fields 7, 8, 41 |
| [TypedLoan](invocation/TypedLoan.cod), [Fresh](invocation/Fresh.cod) | Retained readonly target sees 17 after a write. A separate allocation in N keeps 41 |
| [Forward](invocation/Forward.cod) | First owners inferred, second explicit. A later change affects the second root only. The copied end stays 1 |
| [Wrapper](invocation/Wrapper.cod) | Directly returns the action result through a caller destination. Source and mutable alias still work after G and P retire |
| [Recursive](invocation/Recursive.cod) | The same receiver enters again with a nested context, reads 23, resumes and returns 41 |
| [Active](invocation/Active.cod), [Depart](invocation/Depart.cod) | Supply installed after binding gives 43. A checked departure prints cleanup 90 then 99, preserving 41 |
| [Late](invocation/Late.cod), [FailCancel](invocation/FailCancel.cod), [FailReturnFault](invocation/FailReturnFault.cod) | Failed last component or failed deferred work gives 90, 99, 41. The enclosing call never observes a provisional result |

The previous two-role result mapping lost a third distinct owner. The trial
retains each correspondence in the checked application. The written binder
names belong to the action signature. Checking relates them by position
and authority to the selected method, then applies the actuals of this
call. A clause cannot override the inferred N. Aliases of the same actual
region are allowed. Sharing S with P still gives no permission to allocate
through S. An input with readonly targets cannot supply the writable path.

The ordinary destination is also used for wide results. A fresh view keeps
the locator and controller of each loan and copies the independent fields.
The four-component Parsed here uses six words. On forwarding a view return,
checking compares the declaration and each substituted owner. Lowering
copies its words only on the normal edge. A loan into local scratch fails
even when its layout matches. Earlier variants replaced the invocation
plan with a result-only plan or tried to resolve the result relative to G.
The invocation plan now retains the layout and uses the actual result owner.
For two and three independent words it uses the checked local product size.
Flat products used in the [earlier ordinary](limits/Ordinary.cod) and
[receiver](limits/Parse.cod) attempts still encounter different profile
checks in declaration and execution. The successful reference fixtures
use linked records.

## How much can a relay promise?

[WholeSig.cod](invocation/WholeSig.cod) uses `action[Sig] with M in G`
on both sides and `where [Sig,M,const owner G]`. The occurrence in
`action[Sig]` marks the contract variable. The [literal spelling with
a signature keyword](limits/SigLib.cod) is a separate failed reading.
The variable is opaque to this one-input projection. It preserves the
complete checked invocation, including its binder scope, result mode,
authority, supply and exception checks. The formal and result must agree
on all three declarations. No Monad or parser operation is required.
The checker requires a singleton header and the published body
`return x`. Swapping the result binders or changing the body stops.
This is a bounded specialization, with no general contract manipulation,
overload ranking extension or polymorphic value. Lowering evaluates the
argument once and copies the locator. The selected entry is statically
known. There is no out-of-line call to a synthesized identity.

The [repeated concrete signature](limits/Callable.cod) stops in the
formal/result profile. The [pack](limits/PackLib.cod) parses, but the
booter cannot specialize the caller. A pack of arguments would also need
to scope the owners in the result and carry the checked departures.
The one-line whole contract helper is paid once. [Forward](invocation/Forward.cod)
adds an import and a binding to [Delegate](invocation/Delegate.cod).

[Movement results](movement.txt) come from linked objects with a relocation
observer and an image-side reservation counter. These are whole process
regional requests, excluding the indicated 8,388,624-byte stress arrays
in the last column. Object text includes compiler support. Paths can affect
object sizes.

| Pair | Observed moves per executable | Text bytes | Requests | Other requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Pending / Moved | 8 across the two owner widths | 18,677 / 18,709 | 16 | 144 |
| Storage / Saved | 1 | 14,393 / 14,425 | 7 | 84 |
| Bridge | 1 | 636,591 | 46 | 1,505 |

[Pending](invocation/Pending.cod) moves G before invocation, N and P in
cleanup while the result is pending, and S after return. [Moved](invocation/Moved.cod)
adds the double relay. [Saved](invocation/Saved.cod) changes a concrete
receiver field, moves G and forwards the earlier selection. The original
step is 1. A fresh field read adds 7. Neither double relay adds a regional
request. These two pairs do not establish the cost of a general stored
contract.

## What can retry?

[Mini](invocation/Mini.cod) reduces the problem to one view input, one
owner and a scalar result. `a(c)` returns 41. [The checks](check.py) replace
that single line with `action result = a <|> a; return result(c)` and stop
at 19:21 in all modes. Declaring an action field with the same contract
stops at 12:22. The [full choice](limits/Choice.cod) and [full field](limits/Store.cod)
retain S, P and N. These are two separate obstacles.

* The trial scopes owner binders on local annotations. Name resolution
  rejects the scoped field. Publishing it would also require a recipe
  retaining binder correspondence, a checked read and write contract,
  and a stored call that passes the view and the result destination.
  Today's stored call accepts at most one scalar actual and treats a
  returned locator as relative to G. Simply accepting the declaration
  would lose both the input slots and the independent owner of the result.
* The [unchanged Alternative](../action-syntax-and-pcl/pcl/Alternative.cod)
  requires niladic children. It has no call site at which it can borrow
  an arbitrary view argument again. Its trial delivery cell has a tag
  and one payload word. [Putting a view into Delivery](limits/Payload.cod)
  fails, as does [keeping it in a regional product](limits/StoreView.cod).
  More bytes alone would not give either storage the necessary lifetime.

Three actual application paths separate the obligations.

1. [Repeat](invocation/Repeat.cod) uses pcl ordered_choice with two
   synchronous suppliers borrowing the same view formal. It visits 17
   once on the first hit and 17 then 43 on the second hit or a miss.
   After a miss both pre-existing output fields are still 41. The
   caller handles Absent. The same code [capturing the local
   view](limits/Explicit.cod) passes declarations and provider generation
   but stops in lowering at 48:39. The formal is the supported capture.
   [Twice](invocation/Twice.cod) shows why ownership transfer cannot be
   replayed as a loan. One call accepts the controller, a second rejects.
   This checks ordinary ownership only.
2. [Dynamic](invocation/Dynamic.cod) composes the application leaves via
   monad's imported operator. Each invocation installs a fresh lexical
   context. The caller publishes the view only after successful delivery.
   The results 17, 43 and 0 distinguish left hit, right hit and the
   outer catch. No failed branch publishes a root.
3. [Bridge](invocation/Bridge.cod) combines the two routes. Each Leaf
   borrows a concrete reader, prepares a scoped action, forwards it twice
   and invokes it with the current context. Its external action remains
   niladic. The prepared choice is stored, replaced by two right leaves
   and read again after a move. On input 6 the outer session suspends,
   another choice parses 5 in a fresh context and the outer input is
   restored. The earlier selection still parses 4 and 5. The new one
   misses 4 and parses 5. [Rebinding directly to a leaf](limits/Replace.cod)
   is a separate limit at 88:5. The 107 lines include runner, storage,
   movement and reentry. The bridge itself is the seven-line Leaf block.
   Dynamic has 76 lines and Repeat 77, with fewer controls in each.

[Handled](invocation/Handled.cod) checks a common exception type using
a procedure handler around invocation. A departure on the left runs
cleanup 90 and gives 117 with no retry. An empty miss then a departure
on the right gives 90, 91, 143. Normal results are 17 and 43.
[TwoErrors](limits/TwoErrors.cod) fails at 16:23 **before any invocation**.
Using one shared type instead gives 41. Separately, the stored invocation
checker records only one exception identity. Putting the try directly
inside the [supplier](limits/InlineCatch.cod) also stopped at completion checking in the common
type trial. [effects.py](effects.py) pins the construction discriminator
and the working handler.

The design choice is whether to expose a reusable operation over the
**inputs and result destination** of a whole invocation contract.
Transport alone gives an opaque Sig. It does not justify invoking a
second child with consumed arguments, merging different departure sets,
or storing a fresh result in a graph. A general operator needs proof of
repeatable inputs, a scoped destination committed on success and an
explicit failure path with no delivered value. The bridge pays for
application context and adapts the call instead. No public ABI or choice
semantics are inferred from that workaround.

## Which implementation runs?

[Fresh](dispatch/Fresh.cod) uses [two presentations](dispatch/Select.cod)
compiled in the same program. The script builds one with FirstSide and one
with LastSide. One hidden leaf is stored through both. The receiving code
imports prefer and keep without selecting either implementation by name.

| Demand after keep, rebind and movement | FirstSide | LastSide |
| --- | ---: | ---: |
| Saved invocation | 17 | 17 |
| Fresh prefer(saved, plain43) | 17 | 43 |
| Fresh prefer(plain43, saved) | 43 | 17 |
| Fresh read of the replacement | 31 | 31 |
| Fresh prefer(replacement, plain43) | 31 | 43 |

The [observer](dispatch/observe.c) read the same locator 48 and tag 1
from all four original slots per width. The replacement had tag 2.
The two fresh Pick bodies have distinct image entries. Direct OO calls
on the scoped local actions use the checked receiver method and a live
locator with its controller. For prefer, the public promise fixes the
operation at the generic demand. The slot supplies the invocation. No policy choice remains at that site. Conflicting promises fail in both orders. Weakening
the result to Family removes the stronger proof. Composition then lacks
evidence until the receiving interpretation supplies it. An entered failure
gives 90, 41, 43 in the separate [failure caller](dispatch/Failure.cod).

[Observed native costs](dispatch/observations.txt) per G width are 23
regional requests, 328 bytes apart from four growth arrays. Five initial
words, four 16-byte slots, four replacement words and six 32-byte Pick
records account for that total. The image has a 40-byte entry table
including its sentinel. Disassembly shows ten indirect call sites in the
driver and one in each Pick body. Four direct leaf invocations and six
two-step calls imply 16 invocation dispatches per run. There is no extra
runtime lookup for a promised operation on this path.

[table.c](dispatch/table.c) models a different case where an operation
distinction remains live. A single 16-byte slot carries a locator and an
ID for a combined entry. Independent invocation and operation IDs would
take 24 bytes with these word sizes. The controller is separate.
Independently compiled writer and reader use 72 and 96 image bytes.
Eight invocations and four compositions perform 16 lookups, 48 or 64
linear probes. The reader reverses the entries and adds an unrelated
one. Conflicts and unknown IDs fail before use. The model uses deliberately
assigned stable IDs in a separate file. DBMR encoding is unchanged.

The native [saved-selection control](../action-syntax-and-pcl/links.sh)
retains both direct meanings across reordered builds, alias controls and
both regional widths. Invalid, incompatible and ordinal tags give 92,
and a collision prevents image construction. The stronger
[Durable](dispatch/Durable.cod) stops at 16:24 during construction. This
run therefore establishes neither durable storage of two different
operation proofs behind one invocation nor a need to add such a field.
Native entries remain image-side. Graphs store tags and ordinary data.
Transient activation descriptors outside a graph have their own lifetime.

## Verification and accounting

[check.py](check.py) covers 110 cases per command. [effects.py](effects.py)
adds four per command. Counts include expected rejections and identified
profile stops. The 75424c6 checks add 76 seed reads and 113 cases per
booter command, including shipment, eligibility, successful false and
zero, scoped requirements, reentry, grouping and cleanup. The participant
and ranking suites add 54 and 17 cases respectively in three modes.
The [dispatch checks](dispatch/check.sh), linked observers and grammar
comparisons run separately.

[Grammar output](grammar.txt) uses the complete 75424c6 inputs and edits
with Megaparsec 9.8.3. It retains dependent counts, punctuation, early
commitment, attempted rollback, hints, both groupings, recovery, the
five-way copy grammar and reversal. These measurements apply to the dynamic grammar only. Each of limits, copy and reorder
kept the same allocation counts, requested bytes and symbol counts as
the [prior run](../action-syntax-and-pcl/measurements.txt). The recorded
objects differ by 128 bytes apiece. Source and support counts are unchanged
from the [complete comparison](../action-syntax-and-pcl/README.md#whole-edits-and-costs),
including 555 application lines for Copy versus 320 in the reference.
The incremental compiler patch adds 675 lines across ten CoD files.
No time or throughput claim follows from these sizes.
