# Symbol declarations

Check each client with `cod-booter --check-declarations` and run it with
`cod-booter --run`, using `--ptr-bits 32` and `--ptr-bits 64`.

Quotes calls the renamed procedure directly at 100 before installation.
It then installs that family and changes the rate to 120. `behave` sees
120 and `perform` replays the installation's 100. The producer's lexical
wrapper still sees 120. The expected lines are 100, 120, 100, 120.
NoRate lacks the lexical method's incoming rate. Inactive supplies the
rate and the lexical call checks, but the later `behave` lacks a handler.

[Calls § Declaring a symbol by kind or by type](https://github.com/e-wrks/cod-lang/blob/dd3892e609bf6508a5e67f0989189874e35e4893/spec/Calls.md#declaring-a-symbol-by-kind-or-by-type)

Policy imports the procedure symbol from `cod/lang` and contributes a
method for a manager selected by a Store root. The method renames the
shared owner to G. Its lexical call adds two bytes to the manager's 40
and prints 42 for each owner width. Split and Unrelated reject the method
itself, even with no calls. Split permits two independent owners and
Unrelated omits the nominal manager conformance. Foreign keeps the valid
method but passes an item from another Store, so it fails at the call.

[Manager selection and field policy](https://github.com/e-wrks/cod-lang/blob/dd3892e609bf6508a5e67f0989189874e35e4893/spec/BuiltinModules.md#manager-selection-and-field-policy)

Adjustment checks an exact nongeneric signature through an attached,
type-oriented export. The local method adds 2 and the client prints 42.

Private reads a saved value of 7 after a write of 9 through the installed
reference. Its null pointer selects 41. Pointer selects only the exported
pointer. It prints 41, 0, 43, 0 for an installed null, a present zero,
a nested null and the restored zero.

Scoped installs a loan through a rebindable reference. The first 8 shows
that the write still reached the original target after the reference
changed. The inner scope installs two more targets through two names for
the same symbol. The trace on normal exit is 8, 7, 11, 11, 12, 13.
On a bounds failure the catch first sees the restored 11, giving
8, 11, 7, 11, 11, 12, 13. Both runs preserve the referent writes.

Missing reads a pointer without an installation. BareNull omits the
actual owner on a second installation. Absent requires a present
reference from a nullable read. Readonly tries to write through a
readonly loan. Both compiler modes must reject each client.

NestedQuote installs the same local family twice. The inner replay uses
a captured zero and raises a bounds error. Its catch sees the restored
140 and rethrows. The outer catch sees the current 120 and replays 100.
All five lines are 100, 140, 140, 120, 100. InlineInside keeps a lexical
call at 120 while an inline handler returns 80. Leaving that scope
restores the named handler, giving 100 then 120.

TwoInputs captures rate and fee together. Current, replayed and restored
values give 127, 105, 120, 7. ReplayOverflow installs at maximum UInt64
and 1. Its finally prints 120 and 7 before the fatal addition overflow
exits with status 70. LocallyDischarged supplies the method's own rate
and prints 44 twice. OnlyCapture must fail at installation because the
indirect rate read needs a supply even when no invocation follows.
