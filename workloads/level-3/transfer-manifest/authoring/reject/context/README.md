# Borrowing the parser context

This page records the earlier v0.4.0 experiment. The
[working contract and executable comparison](../../views/README.md)
supersede the lending sketch below. The current checker accepts Indexed
and View, which each return 1. Lexical now passes declaration checking
and still has a hosted layout limit. The script checks these outcomes.

The [working rules](../Rules.cod) pass four references. Source bytes
and their line index share readonly S. Session and diagnostic share
writable P. For example, `expect_chunk` can allocate an expectation
in P. The caller already has permission to do that. The draft lives
in independent N and must remain usable after P closes.

A direct count from the two production bodies gives 16 run, 11 issue,
14 source and two lines arguments. That is 43 context arguments over
16 calls, including the combinators. The named token adapter adds
another three. The [complete count](../README.md#whole-edits) also
includes the runner. This is the work a context abstraction would
have to remove or move.

## What ran under v0.4.0

Run `bash workloads/level-3/transfer-manifest/authoring/reject/context/check.sh`
from the built checkout. The script checks the successful programs and
records the current compiler boundaries separately from language rules.

[Scoped.cod](../Scoped.cod) passes the real decimal parser a bound
borrowed readonly and writes a result through a second borrowed symbol.
The two independent scalars require two declarations and two installs
per invocation. The limit changes from one to two after installation.
Reading `2` succeeds and updates the original destination. A nested
session reads `4` at limit four, rejects at limit three and separately
raises an assertion after success. The outer limit and result are both
two after each return. The outer session stays at offset one. The
driver prints 41. Writing through the readonly symbol fails at the
assignment. These are lexical scalar loans, with the session, source
and diagnostic still explicit.

Moving those two operations to an [ordinary rule](across.diff) stops
at the read of `@bound` under both commands. The [checker](../../../../../../booter/cod/semantics/SymbolicBindingChecking.cod)
accepts locally supplied loans but excludes a borrowed requirement
from its single-word procedure capture path. The first result shows
restoration at the installing scope. It supplies no evidence for
implicit access inside a separately called grammar rule.

| Complete trial | Standalone checking | Hosted command |
| --- | --- | --- |
| [Grouped](Grouped.cod), session and diagnostic constrained to one ParseRun, independent source | Reader stops at 4:30 | Same |
| [Explicit lexical policy](../Lexical.cod), same two scalar loans as Scoped | Owner proof at 28:16 | Lexical result at 13:8 |
| [Indexed](Indexed.cod), just bytes and lines in S, run and issue explicit | Owner proof at 25:16 | Lexical result at 10:77 |
| [Explicit lexical input](../../entry/trials/View.cod), bytes, session and diagnostic | Allocation through P at 15:61 | Same authority boundary |
| [Pass the issue separately](https://github.com/e-wrks/cod-effects/blob/6719bea/papers/examples/dependent-rules/explicit-issue.diff) | Session projection at 15:18 | Lexical result at 10:8 |

The last two cases revisit the earlier comparison. The explicit
lexical record can express the shared roles while its components
remain live. Those roles give no authority to allocate. Passing
the writable diagnostic separately gives the procedure a qualifying
input. The remaining stops are compiler limits. See [lexical records](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#lexical-records)
and [owner-qualified construction](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#owner-qualified-construction).

The [existing symbol rules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#symbol-declarations-and-installations)
provide shared region constraints on grouped objects. Three unrelated
reference declarations cannot prove that the session and diagnostic
have the same owner. Even two pairs constrained to S and P would
need four installations before the first rule, and coordinated
shadowing. A nested run could otherwise introduce just a fresh source
while leaving the previous run active. Requiring named region roots
also loses callers with an arbitrary input owner. Installing an owning
region symbol would change the lifetime contract of this borrowed input.

## Historical lending sketch at 27f1f13

This was pseudocode for a possible language choice. Use one installation that
borrows a lexical record and explicitly lends the caller's existing
allocation authority in P for its dynamic extent.

```text
view Reader[owner S, owner P] {
    const ref bytes:const SourceBytes in S,
    const ref lines:const SourceLines in S,
    const ref session:ParseSession in P,
    const ref issue:Diagnostic in P,
}
view symbol @reader:Reader[S,P] where {const owner S, owner P}

# Runner with explicit source, index, run, issue and permission in P
view input := reader(source, lines, run, issue)
effect @reader := input lending P
effect @reject = () => { return false }
frame(maximum, result)
```

The runner would still need the record producer, two region roles,
four actual references and its existing outer success and rejection
handling. The proposed installation verifies all components and the
authority together before switching the active reader. It can never
lend authority in S through that readonly role. The actual owners may
coincide. Borrowing one reader for an operation would fix its identity,
including each original controller and locator, until that operation
ends. For example, the decimal adapter would be equivalent to

```text
proc number(limit, label, overflow) -> UInt64 {
    borrow @reader as r
    return decimal(r.session, r.bytes, r.issue, limit, label, overflow)
}
```

The two productions could then read as follows. The output and policy
remain explicit. All names for the context-reading adapters below are
illustrative.

```text
proc note(maximum:UInt64, result:InlineFrame in N) -> void where {const owner N} {
    head(result.name, "note", "note name")
    val size <- number(maximum, "note length", "note exceeds 3 bytes")
    space()
    token(":")
    bytes(result.payload, size, "note byte")
}

proc frame(maximum:UInt64, result:InlineFrame in N) -> void where {const owner N} {
    attempt_head(() => {{
        head(result.name, "frame", "frame name")
        token("[")
        space()
    }})
    val size <- number(maximum, "payload length", "payload length exceeds 65535 bytes")
    space()
    described_token("]", "closing payload bracket")
    space()
    token(":")
    bytes(result.payload, size, "payload byte")
}
```

There are seven adapters here. Each would have to borrow once and
supply the relevant references to named, decimal, skip_manifest_space,
expect, payload, rewind or described. The last adapter also calls
expect. It must bind the label to that exact child. The 43 written
arguments would disappear from these productions. The projections,
owner checks, incoming requirement, and setup would remain. A lexical
alternative could pass a view explicitly at each of the 16 sites,
plus a qualifying writable input wherever P allocation is needed.
It keeps the dependency visible without changing dynamic binding.

A shadow must restore the complete outer reader on normal return,
synchronous rejection and exception, including the outer allocation
permission. An observer catching its child's rejection must still
see the reader for that child when processing rollback. Keep that
reader installed around the observer, with the rejection guard
**inside** it. For example, a nested parse of `4x` inside an outer
parse of `2` must finish its own diagnostics at offset one before
restoring the outer count and colon hints. A saved or transferred
callback cannot outlive the selected activation or any of its owners.
A successful draft in N must store only the independent result. No
loan of the reader or its diagnostics can be published in that draft.

The subsequent design uses ordinary view permissions at installation.
The [dynamic reader](../../views/dynamic/InlineFrame.cod) shows the
actual syntax and the complete adapters.
