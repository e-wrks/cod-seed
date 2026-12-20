# One executable manifest order

> **Regular replay.** This comparison uses [`either`](../../../booter/library/monad/__modu__.cod) to combine Boolean stop signals. The [infix reader](../parser-authoring/Regular.cod) instead selects `Alternative[Parsing]` through the manifest cap. The [pre-migration controls](https://github.com/e-wrks/cod-seed/tree/ca2269d679401abfe8ff8fd4bc40800d2060ae88/workloads/level-3/composition) keep the former library spelling. The earlier measurements below refer to their pinned revisions.

In the [copy edit](copy.diff) the author decides which parser to try first in one place.

```cod
action rule = either(either(either(either(note, frame), reference), copy), route)
```

On `frame first [4]:ABCD` followed by `copy dispatch from notice`, the first
declaration covers [0,20) with payload [16,20). [Exchange two operands](flip.diff)
and the reference rule misses `=` at 12. The inline rule still succeeds.
Both orders then read the alias [21,46). With the same single edit, the
Megaparsec 9.8.3 control reports the missing `=` and recovers the alias. The [previous closed signature](../declarative/README.md) needed a
second order in the implementation.

This is an [authoring experiment](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7736821862).
It uses CoD v0.4.0 [bottom-returning here symbols](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#bottom-returning-here-symbols)
and the working [type literals](https://github.com/e-wrks/cod-lang/blob/9e12d921ef3ab76260c5e14c7c3490eee0233af3/spec/Source.md#type-literals).
The Boolean adapter lives with the workloads. The [migration](https://github.com/e-wrks/cod-lang/blob/656d451e169c9b67ac62444f9454a0b09e6dd34c/spec/libraries/Monad.md#migration-from-v060) keeps the Boolean receiver family distinct from the choice operation.

## Which inputs drive the action?

* [Configured](Manifest.cod) uses ordinary callable records. The frame carries
  its maximum, reference and route each carry a leading byte. The two inputs
  for delimiters are tested with the grammar's fixed spellings.
* [Static inputs](static.diff) use `leaf(Frame)` and its siblings. The checked
  type-qualified call selects a tag. The factory materializes a callable
  record for each tag in the grammar region. The tag dispatch names the
  productions but imposes no retry order. Swapping just the two literals,
  holding the action expression fixed, also changes the parse.
* [Mixed](mixed.diff) uses literals for note, reference and copy, a configured
  frame and a configured route. The order test crosses these two kinds of leaf.

All three compose **runtime actions**. Changing the frame argument from
65535 to 3 rejects four bytes at 14 in configured and mixed and has no effect
on static. That isolated test keeps the original overflow message in both
languages, so its hardcoded 65535 is stale for the smaller bound. All drivers
pay for the common configuration even when the static variant ignores it.

Direct [type-literal choice](../declarative/trials/Unbound.cod) still stops
at import interpretation. The [applied bound](../declarative/trials/Overload.cod)
stops earlier in the reader. Other retained trials isolate a
[generic factory](trials/Leaf.cod), [explicit placement](trials/There.cod),
[a procedure](trials/Proc.cod), [a bodyless tag](trials/bodyless.diff)
and [inline construction](trials/inline.diff). A new static production
still needs a declaration, tag, dispatch arm and materialization. There is
no general type-level binary grammar interpreter in this comparison.

## Who observes a failure?

[Mapping](../../level-2/callback-transfers/Mapping.cod) runs
`count >>= body` and `counted <&> is_empty` with a single invocation guard.
[Ticket](Ticket.cod) carries a nominal complaint on the same route.
The [mapper observer](../../level-2/callback-transfers/mark.c) sees exactly
2, 0 and 4 in this order for both implementations.

| Input | Limit | Body entries | Mapper entries | Span | Result |
| --- | ---: | ---: | ---: | --- | --- |
| `2 : x` | 3 | 1 | 1 | [3,5) | false |
| `0:` | 3 | 1 | 1 | [2,2) | true |
| `4:ABCD` | 3 | 0 | 0 | [99,99) | failed count |
| `4:ABCD` | 65535 | 1 | 1 | [2,6) | false |
| `2:x` | 3 | 1 | 0 | [99,99) | short body |

The [Counting cap](Ticket.cod) carries the context and the rejection handler across the bind and mapping. The nested tracing probe also needs `@print` because the inner driver prints from the body. The ordinary grammar keeps its original two permissions.

The previous [placeholder zero](../declarative/Payload.cod) still reaches
a mapper on the two failures. In the [nested edit](trials/nested.inc) an
outer zero-length body catches an assertion from a nested invocation,
then observes a nested short body. The outer action resumes with its own
context and successfully maps zero. Separate probes check cleanup on
rejection and exception, no rewind of the exception and restoration of the
outer handler.

On `ab`, a branch consumes `a`, misses `!` at 1 and rewinds. The next miss
writes `?` at 0. Both designs can recover the previous expectation and
unexpected extent [1,2), even across an inner run. Neither registers a
speculative failure. When asked to choose, public ordered choice and
Megaparsec report `?` at 0. Retaining a complaint and selecting the final
diagnostic are different operations.

| Exit | How the earlier error survives | Inner 32 requests / bytes | Outer 64 requests / bytes |
| --- | --- | ---: | ---: |
| [Protected state](State.cod) | Snapshot before reuse of scratch | 12 / 292 | 12 / 364 |
| [Nominal ID](Ticket.cod) | Immutable snapshot per rejection, linked by run | 20 / 436 | 20 / 564 |
| [Readonly loan](trials/Loan.cod) | Signature rejected, also [without explicit owner](trials/LoanLocal.cod) | — | — |

The ID probe also uses an independent 64-bit run to issue the outer
handler's ID (5 requests, 192 bytes). IDs 0 and 1 identify different
snapshots. ID 2 misses at that point. Lookup walks from newest to oldest
because the [array trial](trials/Array.cod) stops in construction. A
nominal integer by itself cannot prove run identity. Keep it private to
its run. The probe measures the two exercises with mapper runs excluded.
Read the width column for this observer since its first column labels
nesting depth using the manifest's region names.

The full reader uses protected state. It has the smaller measured scratch
cost and needs no ID plumbing. The dependent productions still use
[local typed results](../transfer-manifest/authoring/views/dynamic/InlineFrame.cod).
The bind and map comparison above is a separate executable consumer.

## Commitment and lifetime

[Alternatives](../declarative/Alternatives.cod) gives each invocation a
fresh entry for a cut-free chain. A miss, even after consumption, lets the Boolean action continue. On retry,
ordinary ordered choice observes the accumulated left failure before the
next parser runs. No replay is needed. [Branches](../declarative/Branches.cod)
checks the four outcomes, successful false, hint retention, reentry and
commitment. Ordinary [Boolean actions](../declarative/Booleans.cod) keep
their own behavior. The [guard](../transfer-manifest/authoring/reject/Reject.cod)
uses cursor progress for these forward reads and explicit rewinds.
A custom parser moving the cursor independently would need its own evidence.

* [Grouping](../declarative/Grouping.hs) on `ab` commits at 1 either way.
  The left fold expects `r` at 1. Explicit right grouping expects `!` at 2.
* On `frame dispatch ?` the five-rule fold expects only `=` at 15.
  The earlier procedural helper also expects `[`. Both recover the copy
  at [17,42). The list trial separately checks strict and mixed recursion
  on 19 expressions, with 3 and 9 published declarations respectively.
* The [drivers](../declarative/drivers.diff) reuse a grammar after
  `choose` returns. Each session has fresh checkpoints and drafts in P.
  Only the winner publishes to N after the terminator. Recovery registers
  once, retaining prior output. The drivers check output after P closes
  and read successful payload bytes from the still-live input.

## Cost to the author

[Counts](counts.py) use nonblank lines including imports and comments,
with changes measured against the preceding column. The CoD rows count
`Manifest.cod` only. The Haskell file includes the report, probes and
command driver. The totals have different boundaries.

| File | Two limits | Add copy | Move copy after route |
| --- | ---: | ---: | ---: |
| Megaparsec | 313 | 320 (+8/−1) | 320 (+1/−1) |
| Procedural control | 90 | 104 (+16/−2) | 104 (+4/−4) |
| Configured | 180 | 191 (+12/−1) | 191 (+1/−1) |
| Mixed | 185 | 195 (+13/−3) | 195 (+1/−1) |
| Static inputs | 181 | 191 (+11/−1) | 191 (+1/−1) |

The application edits for adding copy include its spelling, caller and
typed result. The [configured edit](copy.diff) adds six production lines,
four callable lines, a construction and the replacement expression.
[Mixed](copy-mixed.diff) and [static](copy-static.diff) pay for tag handling.
[Moving copy](reorder.diff) costs the same as in Haskell.

* **Five productions and selection.** Haskell spends 34 lines on the
  five productions and 7 on declaration choice. CoD spends 22 in InlineFrame
  and 20 in Manifest, then 10 in `choose` including its signature, the five
  bindings and the action. The runtime leaves require 23 additional
  lines (27 mixed). The copy and reference rules share the alias result.
* **Other application work.** Haskell has 28 lines for imports and types,
  41 for tokens and counted bytes, 2 for line end, 6 for recovery, and
  202 for report and driver. CoD Manifest has 13 setup lines, 10 for line
  end, 19 for the view, 9 for branch and frame entry, 18 for terminals,
  4 for adapters, 7 for Plan and invocation, 6 for the factory and 52 for
  draft setup, running and publication. InlineFrame adds 21 for setup,
  18 for terminals and 29 for its runner. Reference and Route add 7 each
  and ManifestTokens adds 40. This includes the second parser context
  inside InlineFrame and a conservative outer rejection installation.
  The CoD edit and probe drivers add 149 and 143 lines including recovery.
* **Reusable support.** Alongside installed pcl and monad, the reader uses
  72 lines in [Reject](../transfer-manifest/authoring/reject/Reject.cod)
  and 63 in [Alternatives](../declarative/Alternatives.cod). These count
  both complete modules including unused exports. The independent bind/map
  demonstration occupies 72 lines for protected state and 127 through
  the last trial for Ticket including its store and primitive adapters.
  The mapper is a shared one-line import.

The one-line reorder is real. Setting up a new grammar still requires
considerable work in the application, particularly the terminal adapters,
callable records, run context and copying each winning span. This comparison
does not settle the public API.

## Storage and replay

On the 21-line copy file the Linux observer saw these calls to reserve
storage and requested bytes. The procedural driver runs one session.
The other drivers run twice with the same G, changing both P and N.
Each output takes 3 requests and 144 bytes. It holds the current result
of each kind, with a trace for every statement.

| Variant | Grammar G32 | Scratch P64 | Object bytes | Defined text symbols |
| --- | ---: | ---: | ---: | ---: |
| Procedural | 3 / 10 | 190 / 5408 | 942512 | 277 |
| Previous configured | 13 / 180 | 281 / 9776 | 1036384 | 317 |
| Configured | 13 / 166 | 281 / 9776 | 1024352 | 316 |
| Mixed | 13 / 187 | 281 / 9776 | 1027520 | 321 |
| Static inputs | 13 / 194 | 281 / 9776 | 1028440 | 323 |

For all three new variants P32 takes 281 / 8376. Moving copy after route
takes P64 to 291 / 10043. Object sizes include the driver and dependencies.
The observer prints depth label, width, root extent, request count, requested
bytes, used bytes and capacity. No optimized timing comparison was made.

Use the normal Linux build, GHC with megaparsec 9.8.3 and parser-combinators
1.3.0 and [the paper controls](https://github.com/e-wrks/cod-effects/tree/9cee318fc34a4e24ab77d4dc59debf4d20761803/papers/examples).
Run from the cod-seed root with a sibling cod-effects checkout.

```sh
tmp=$(mktemp -d)
git -C ../cod-effects archive 9cee318fc34a4e24ab77d4dc59debf4d20761803 papers/examples | tar -xC "$tmp"
examples=$tmp/papers/examples
c=workloads/level-3/composition
d=workloads/level-3/declarative
for t in build/bin/cod-booter build/checked/bin/cod-booter; do
    bash "$examples/ParserMapping.sh" "$PWD" "$t"
    bash "$c/rejection.sh" "$t"
    bash "$c/check.sh" "$examples" "$t"
    bash "$c/check.sh" "$examples" "$t" --leaves
done
bash "$c/check.sh" "$examples" build/bin/cod-booter --counts
bash "$d/check.sh" "$examples/dependent-rules" build/bin/cod-booter
bash "$d/lists.sh" "$examples/grammar-authoring"
```

The scripts reconstruct prior sources from Git in temporary directories.
For each input form they check 15 probe observations at each edit, the
15 then 21 declaration rows and eight trivia cases. The two five-rule
edits also check both two-line grouping and order files. The flip and
smaller limit are separate derivatives of the copy stage. The original
paper mapper script expects the old failures and verifies their origin.
