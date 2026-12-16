# Action syntax and pcl choice

One [implementation](pcl/Alternative.cod) of the monad library's `(<|>)`
runs in a single native [consumer](cases/Values.cod) at Boolean, UInt64 and
nominal Node. A second consumer composes the manifest rules with the same
files. The library knows neither the leaves nor the application's Reader.
This is a private experiment on [28ee9ae](../fused-action-evidence/README.md).
The installed pair and public libraries remain at 1259b0c.

Use v0.4.0 [Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#callable-selection-and-storage)
and [Modules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#public-selectors),
the [graph storage clarification](https://github.com/e-wrks/cod-lang/blob/2361ac9/spec/Regions.md),
and the proposals for [action contracts](https://github.com/e-wrks/cod-lang/blob/311679a/spec/Calls.md#proposed-capability-contracts-for-actions)
and [selection](https://github.com/e-wrks/cod-lang/blob/26327f8/design/CapabilitySelection.md#selection-with-a-single-computation-family).
[EffectfulLambda](https://github.com/e-wrks/cod-effects/blob/4f5aa8e/papers/EffectfulLambda.md)
and [OsOP](https://github.com/e-wrks/cod-effects/blob/5ec44c2/papers/OsOP.md)
remain discussion inputs. No release or API decision follows from these runs.

## Reproduce

Run from the primary cod-seed root with the existing SDK and 1259b0c build,
a free private bootstrap slot and a local cod-effects checkout containing
06e4698. Use GHC with Megaparsec 9.8.3 registered. Give the build script
a fresh directory. It builds a private seed and a first-stage booter, compares
the generated C provider and header with the installation and links its
unchanged runtime archives. It applies the historical **compiler** changes
in order. All active application sources use the new contracts directly.

```bash
set -euo pipefail
ulimit -s 65536
n=workloads/level-3/action-syntax-and-pcl
out=$(mktemp -d /ws/EvtWorks/cod-stages/syntax-review.XXXXXXXX)
export TMPDIR=$out
mkdir "$out/effects"
git -C ../cod-effects archive 06e46989e8e5bf4ede2e4d5331b23ecc9227aa6b \
    papers/examples | tar -xC "$out/effects"
bash "$n/build.sh" "$out/trial"
tool=$out/trial/build/bin/cod-booter
python3 -B "$n/check.py" "$out/trial"
python3 -B "$n/participants.py" "$tool"
python3 -B workloads/level-3/generic-action-architecture/rank.py "$tool"
bash "$n/links.sh" "$tool"
bash "$n/grammar.sh" "$out/effects/papers/examples" "$tool"
```

[links.sh](links.sh) retains expected negative diagnostics from
placement.sh on stderr. [grammar.sh](grammar.sh) checks independent expected
rows, including the short payload and reversal edits. It links the input
reader to the allocation observer. The [recorded run](measurements.txt)
gives object bytes and text symbol counts followed by owner, pointer width,
root bytes, requests, requested bytes, used bytes and reserved bytes.
Object sizes can depend on path lengths. Allocation counts cover graph
owners. No optimized timing or stack-depth comparison was made here.

## Reading and checking

[seed.patch](seed.patch), [compiler.patch](compiler.patch) and
[library.patch](library.patch) separate the trusted reader, checked compiler
and staged monad migration. The reader accepts signature-only contracts,
`with M`, checked departures and placement. Action `on P`, `from F` and
`from (@s)` have no translation or compatibility route. The call method
infers its needs. Ordinary symbol selection, relation derivation and
procedure clauses retain their own paths. Inferred symbol sets still exist
in the checked representation. Removing the old spelling does not erase
an invocation obligation. Only an implementation block can write an
explicit list such as `with (@trace)`.

[check.py](check.py) runs the two readers on unused declarations in a
separately selected module, including nested inputs and results, and checks
declarations, C providers and execution. A failed provider must leave no
output. The final run checked 76 seed parses and 113 inputs in each of
the three booter modes, including expected stops. The seed parses the migrated monad and the generic implementation
with a small ordinary driver. Full pcl and shipment run through the booter.
The seed still stops on unrelated source profiles, for example pcl/Run.cod
at 12:13 and shipment.cod at 22:9. This is neither a seed action execution
claim nor a checked successor installation.

* [Environment](reader/Environment.cod) needs build at construction and
  trace at invocation. The inner installation, cleanup and caught failure
  give 41, 90, 42, 41, 90, 41. The unused member of an overload family still
  contributes its incoming requirement. The [shipment](clients/shipping.cod)
  control includes a borrowed intermediate, explicit join, the original 31
  observations and four separate eligibility calls under changing supply.
* [Dispatch](reader/Dispatch.cod) calls [observe](reader/Need.cod). An
  omitted environment and the explicitly selected alias of trace allow
  17 or 43 under the live installation. Preparation alone needs neither.
  A different declaration named trace or an underdeclared list fails.
  The written superset needs its extra symbol on invocation. This treatment
  of a superset remains a trial. A driver invoking neither child reaches
  the written case failure and retains 99 through the catch.
* [Participants](participants.py) repeats 54 comparisons in all three modes
  with the prior generic vocabulary in its own prefix. The selection comes
  from either participant in one prepared graph. The two sides give 17/43
  or 43/17. Inference and keep retain stronger evidence. Explicit family-only
  boundaries weaken it. The earlier rank checks retain mandatory parents
  and diagnose missing supply after selection.

## How the library gets a result

[Boundary](pcl/Boundary.cod) owns the live Context and installs its private
view symbol around the supplied body. Each invocation delegates to the
existing ordered_choice in the current run. The two synchronous suppliers
share a lexical Delivery cell. Its pending arm has no value. Each supplier
writes the produced arm only after its child returns. An empty failure may
therefore be replaced by the second child. The parse outcome governs retry
even for a zero or false value. A real exception leaves through the call
before the result match. Neither a checkpoint nor a grammar-specific
adapter appears in the public contract.

The compiler checks a bounded generic body form. It verifies the two-arm
sum, its selected field and parameter, the two assignments and calls, the
ordinary imported two-supplier procedure and the returned case with a
throwing default. It retains the selected procedure and inferred needs.
Lowering outlines the two suppliers and uses a two-word cell and two
four-word descriptors per active invocation, ten words before other
temporaries. Other generic statement forms still require
separate compiler support. Procedure identity, payload type and field accesses
come from the source. There is no dispatch on parser or grammar names.

* [Values](cases/Values.cod) checks that false and zero stop before
  contrasting successes. A plus selects node 3 in one visit. An x takes
  the second arm and selects node 1. A question mark leaves the cursor
  and publication count at zero. The caller reads the tree after scratch
  closes and obtains 41, 17 and 0. This is an input-driven index into an
  existing tree. Direct multiword [Tree](limits/Wide.cod) stops at the
  receiver result at 7:27. A general record or loan result would need its
  checked representation, storage and lifetime through both callbacks.
* [Run](cases/Run.cod) and [Leaves](cases/Leaves.cod) distinguish both
  groupings on ab. Left reports r at 1 and right reports ! at 2, each
  with three visits and cursor 1. Two completed pairs give r at 1 with
  four visits. Other calls cover an empty success retaining a hint,
  rewind, committed failure, empty failure, reentry and exceptional cleanup.
  Bounds failure retains 41. The observer counts one cleanup per visit.
* [Move](cases/Move.cod) and [Departure](reader/Departure.cod) force backing
  movement in G at each owner width. The saved choice still gives 17 and
  a fresh read gives 43. The saved throwing action prints 17, cleans up
  with 90, and reports 41 under the later installation. Its replacement
  prints 31. The access controls deny a second owner, construction with
  const authority, escape and a call after the active installation ends.
* A local field can accumulate checked invocation needs. The [split
  edit](cases/split.diff) would add a private requirement to an imported
  field. All three modes stop at the write at 11:9, even if the reader
  would install it. Removing that installation also fails. Installing
  around the write alone fails at 13:9. Replacing the same field with
  another leaf of unchanged requirements succeeds under its supply and
  rejects when the supply is absent. A separate [factory](limits/factory/Stock.cod)
  stops on the exported result at 6:40. Generalizing the split needs an
  expressible field guarantee or a checked summary of all writers.
* [Saved actions](saved.py) use stable graph tags across independently
  built readers, reordered definitions and aliases. Unknown, wrong-branch,
  incompatible and ordinal tags give 92. The separate image construction
  control rejects collisions. Native entries used only by transient
  activation descriptors never become graph fields. The image table
  comparison is a separate model.

## Whole edits and costs

The [application](grammar/Leaves.cod) owns its source, drafts, domain
actions and publication after a terminator. Its private reader symbol is
independent of pcl's active context. The [copy edit](grammar/copy.diff)
adds one rule and one operand. The [order edit](grammar/reorder.diff)
changes only the expression. Reversing frame and reference gives the
expected failure at 12 followed by the alias. The grouping discriminator
expects only '=' at 15 and recovers the alias at [17,42). A smaller maximum
changes acceptance of the same count. Each of limits, copy and reorder
also runs the 15 hosted probes. The linked comparisons repeat the actual
inputs in fresh sessions using both P widths.

Nonblank source lines include comments. Leaves includes preparation and
the application's context. The common 216 lines are ManifestTokens,
InlineFrame, FrameReference, Route and Reject. The linked Edits driver
adds 149 lines. The 143-line Observe probe driver is separate. Haskell
counts its own grammar, helpers and driver. The figures measure source size. Effort per line can differ.

| Edit | Leaves | CoD with common files and Edits | Reference.hs | G requests / bytes | P requests / bytes at 32 and 64 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Limits | 178 | 543 | 313 | 11 / 133 | 152 / 4541 and 5253 |
| Copy | 190 | 555 | 320 | 13 / 166 | 260 / 7200 and 8600 |
| Reorder | 190 | 555 | 320 | 13 / 166 | 270 / 7379 and 8867 |

The shared implementation, family and boundary cost 24 + 17 lines, plus
seven lines for Alternative and fixity in monad. The copy edit is +13/−1
in Leaves. No provider edit is needed. N retains three requests and 144
bytes per run. The [prior generic trial](../fused-action-evidence/README.md#application-and-support-costs)
used 208 application lines in Leaves and Prepare, a shape-specific adapter,
and 17 G requests for 230 bytes in Copy. Eliminating four intermediate Plan
holders saves 64 requested bytes. The prior concrete and direct application
controls remain pinned separately. The compiler cost is substantial, with
746 additions and 389 deletions across 16 booter files, plus 145 additions
and ten deletions in the seed, measured against the assembled predecessor
with git apply --numstat. These are private source changes only.
