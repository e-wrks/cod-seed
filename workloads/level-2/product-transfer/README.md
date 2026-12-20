# Publishing a parsed node and mapping a cycle

Run after the regular bootstrap, from the checkout root.

```sh
python3 -B workloads/level-2/product-transfer/check.py build
python3 -B workloads/level-2/product-transfer/check.py build build/checked/bin/cod-booter
```

[CoD v0.6.0 Transfer](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/Transfer.md)
governs the operations. [GraphTransfer](https://github.com/e-wrks/cod-lang/blob/v0.6.0/design/GraphTransfer.md)
gives the examples. The actual manifest publishes at the end of a successful
line in [Regular.cod](../../level-3/parser-authoring/Regular.cod). Its
[reader replay](../../level-3/parser-authoring/regular.py) checks all six
offsets after the next line fails and scratch closes.

* Payload checks the typed bits write, its live readonly result and a
  retained alias. These cases also run through trusted seed translation.
* Through starts with crossed bindings to 10 and 20. Ordinary transfer writes
  through the first before reading the second and leaves both at 20. A field
  list changes the bindings and preserves the two distinct incoming values.
  The script also checks an imported policy, fixed slots and checked nulls.
* Paths uses equal payloads, both prior topologies and reversed field-list
  order. Each run checks the targets after closing the source region.
* Tags transforms 40 to 41 at construction. A separate observed version
  adds one small region acquisition to the constructor. The native observer
  counts one entry per original construction across both pointer widths.
* Chain maps a cycle back to the destination itself. A separate visitor
  checks all 601 payloads and the closing edge. The linked run forces real
  backing moves. A capped destination fails during discovery, leaving the
  original value and null edge readable.

The checked regional mapping covers one fixed owner pair per operation,
fresh children and listed recursive edges. It reserves before following
edges and fills the root last. The lookup key includes the type and locator
within that source. Five transient words per visited target hold two links,
the type and the two locators. Linear lookup gives quadratic worst-case time.
No session bytes enter either graph. The graph cases exercise the checked
booter. They do not establish trusted translation of field lists, user
methods, explicit sessions or manager selection.

Components selects a local same-type procedure for two Tag fields. Each
call uses the actual owners and the caller's live fee. The trace records
entry and cleanup. The checked departure on a zero code must skip later
fields without undoing an earlier completed write. Crossed references,
growth in the method, an unrelated overload, a duplicate, a missing fee
and an uncaught error distinguish this path from payload replacement.
The explicit operator and a renamed import are also called directly.

This field path handles a single selected local procedure repeated at
matching ordinary product fields. It does not yet combine multiple
different procedures, nullable components, or a component method with
mapped children. The imported example uses explicit calls. Imported
infix selection is separate.

Rings reserves the members of a required-reference cycle, writes each
field directly and compares the closing edge with the original root.
The group profile uses a prefix of regional reservations in declaration
order. It admits integer writes and direct peer edges. The check rejects
an unbound or premature use, a missing or repeated write, a different
owner and publication to an outside slot. The 48-byte limit control
uses this runtime's 64-bit layout to fail the single new child reservation.
The old root must still point to itself with key 7.

### A written correspondence

[CoD v0.6.0 transfer sessions](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/Transfer.md#transfer-session)
supply the implicit root before a participating procedure runs. Session
looks up that root from its child, then fails in the child's finally.
The parent catches the failure and sees no child mapping, but still
writes 41 through its original root. The success control sees both
registrations. A nested transfer to a different owner sees only its own
root. The explicit call and the renamed intrinsic use the same checks.

The checked path covers a local same-type procedure with two regional
record loans, present named operands in their respective owner roles and
a writable target. Each distinct pair costs seven transient words plus
the existing cleanup allocator overhead. Lookup scans registrations and
the reverse check shares the same scan. Repeated registration does not
allocate. No entry is stored in a region or an image. This fixture tests
previously initialized targets. It does not establish independent helper
requirements or mixed intrinsic and written recursive walks.

Written uses the [published Link procedure](https://github.com/e-wrks/cod-lang/blob/v0.6.0/design/GraphTransfer.md)
instead of the short policy. The checker verifies a local same-type
initializer with direct scalar field writes and one required edge.
A saved child is looked up once. A hit can close that edge. A miss
reserves in the destination, registers before descending, then connects
the fresh target only on successful return. No pending payload read or
early publication is admitted. This proof covers the two straight-line
arms in the example. The written calls recurse on the native stack.
The intrinsic walk uses an iterative work list.

Borrow exercises a direct private procedural helper with the original
two arguments. The checked transfer supplies the root even if only its
helper uses the symbol. Calls from outside that transfer, a different
target and a terminal transfer to the helper reject. The profile does
not publish the helper requirement across modules.

### Which manager receives the request?

Managers records calls in two roots of the same region. The outer
construction selects one pool and its initializer selects another.
During the inner transfer the second pool fails on its second request.
The catch prints 73, the untouched pointer prints 91 and a later copy
returns 17 under the first pool. Final counts are 2 and 52, starting
at 0 and 50. The other controls cover two distinct equal children, a
different destination region, `by noreuse`, restored selection on failure
and both ring procedures.

Mapped misses use the checked fixed-size claim path for a single
nominal child type, then reserve fresh storage on a miss. The fixtures
count the selected calls and use managers that decline storage. They
do not test reclamation, mixed managed layouts or allocator pairing for
a custom recycled extent. No reservation is rewound by session cleanup.
