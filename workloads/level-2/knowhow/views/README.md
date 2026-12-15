# Free operations borrowing a lexical record

Run `bash workloads/level-2/knowhow/views/check.sh` from the repository root.
Pass a booter path to check a particular installation.

* CheckCount starts at 39. The bound on Read is defined in Head. The client
  selects CounterImpl, calls its free operation under a rename, calls Read
  and then forwards through a second constrained procedure. Each advances
  the **same slot** once. An unconstrained generic takes the view without
  advancing it. Inside lends a dynamically installed view to that generic.
* FixedHead instead fixes the imported Count and varies the limit type.
  The implementation forwards the slots to Data.add. FixedUse and
  Checked add 2 to 40 and obtain 42 directly and through the bound.
  With a bare 2 the default Int64 has no Fixed implementation. A UInt64
  default gives 42. A typed UInt64 input for the same T gives 42 with the
  bare input in either position, even with the usual Int64 default.
  Another module’s Count has the same
  spelling and layout and fails the fixed signature.
* Worlds calls the same relay with two independently selected implementations
  on Count. One advances to 41 and one returns the limit 42. Reverse the
  imports to vary which implementation the compiler encounters first.
* Repeated checks two occurrences of the same type parameter. The checker
  accepts two Cell[UInt64] views and rejects Cell[UInt8] for the second.
  This is a declaration check only. The applied cell layout is outside the
  hosted examples.
* A dotted method alone supplies no free operation. A second implementation
  conflicts in either selection order. The script also varies callable
  kind, access, ordinary loan versus view, allocation authority, local
  installation and a readonly relay.

The demonstrated imported concrete records are closed. Their defining
module knows the fields. The adapters borrow the slots opaquely. Generic
forwarding here has a view and one independent scalar. For component
owners, movement and `@reject` see the [parser clients](../../../level-3/transfer-manifest/authoring/views).
The narrowed relay and nominal mismatch still have generic diagnostics.

[CoD v0.4.0 Calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md)
and [Storage](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#lexical-records)
govern operation selection and view formals. The
[working view borrow rules](https://github.com/e-wrks/cod-lang/blob/32688b19c3649b34c69b875631a3fc70ea31ac05/spec/Calls.md#borrowing-a-lexical-record)
also cover the installed view.
