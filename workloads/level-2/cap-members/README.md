# The parser session and the rejection destination

Run the following from the repository root against a matched regular build.

```sh
python3 -B workloads/level-2/cap-members/check.py build
python3 -B workloads/level-2/cap-members/check.py build build/checked/bin/cod-booter
```

The [v0.5.2 declaration proposal](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Source.md#cap-declarations-and-binders)
and [member selection rules](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Modules.md#selecting-cap-members)
apply to the [parser example](https://github.com/e-wrks/cod-lang/blob/v0.5.2/design/ParserCombinatorLibSupport.md#keeping-the-current-session-private).
Library owns a private view. The client installs the public handler through
Manifest. Its call prints 8 from the active view and 41 from the handler.
A second supplier with identical source has its own private view.

For the parser control, the script uses the earlier free-symbol Boundary
caller in a temporary library beside the regular compiler. It changes the
two declarations and qualifies their uses. Manifest exercises both spellings
of the handler, reports the offset, preserves 41 on failure and restores the
cut count on all three inputs. This control exercises the ceiling through the
ordinary symbol operations. Checking presentation and invocation of an
action under that ceiling is a separate obligation.

The checked table covers the private view, the public synchronous handler,
and the plain UInt64 value shape. Extension and inclusion preserve origin.
A member can be in the full table even if its spelling is inaccessible.
Member access needs no new runtime descriptor. The matrix exercises explicit
imports, aliases, two forms of republication and named and wildcard member
selection. It does not test module defaults or general inheritance of knowhow
implementations.

## Admission and calls

[Calls § Asserting and forwarding a cap](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#asserting-and-forwarding-a-cap)
gives the contract for the local bindings.

* [Contracts](Contracts.cod) uses four presentations of one silent receiver.
  The two empty caps give 82 together. A bare copy and a separately presented
  action see 47 after a write. Two caps with the same ceiling still have
  different identities.
* [Bill](Bill.cod) prepares one receiver and calls it with the current fee.
  The inner invocation gives 1150 and the saved selection gives 230 after
  restoration. An idle price needs no current fee. Evaluating a receiver
  initializer that reads the fee does need one.
* [Read](Read.cod) gets 41 from the configured bias, session and draft.
  Replacing the implementation with a silent one gives 31 and leaves
  all three requirements in force at invocation.

The script removes each required supply separately. It also checks that an
ambient supply cannot admit an idle receiver under a narrower cap. A repeated
direct member name fails at declaration. Distinct inherited members fail only
when a selector would have to choose between them. Each diagnostic retains
the competing origins.

[Idle](Idle.cod) exercises the [output obligation](https://github.com/e-wrks/cod-lang/issues/71#issuecomment-7878933192)
before the command supplies output. It must fail at the presentation even
without a call. The positive control includes the selected symbol and
prints 19 on demand. The test varies aliases, cleanup, local and imported
helpers and an unused overload. [Selected](Selected.cod) exercises a
procedure functor, its singleton and the direct call under Manifest.

[Numeric inference](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Source.md#numeric-inference-and-text-literals)
applies once a formal is known. The checked output operation currently asks
for UInt64. The trusted translator can output additional primitive scalars.
A selected UInt8 action accepts 255, rejects 256 and keeps an already typed
UInt64 distinct. A numeric brand still needs an explicit assertion.

## A stored parser action

[Plan.cod](Plan.cod) returns the entire grammar region and reads its
required readonly plan root under two supplies. The same selection
reads a different draft on the second call. It returns false then true.
Both calls consume a byte and cut. The offset, active count and restored
count give `1 8 7` then `2 8 7`. Saving the field before entering the
supplier works too. Even a silent implementation requires the whole
declared ceiling on invocation.

[Replace.cod](Replace.cod) uses a separate writable root. The saved
read keeps the old method and receiver. A fresh read observes the new
pair, sees the subsequent edit and survives restoration of the original
field. The trace is `41 73 79 41`, including when the linked observer
forces a backing move. A throwing right operand runs cleanup and leaves
the field unchanged. This tests an abrupt departure before delivery.
It does not test an action-valued pending return cancelled in cleanup.

The graph keeps its 16-byte field with an owner-relative receiver and
a tag at byte 8. The compiler keeps the nominal cap in the recipe and
contributes one additional type key for a capped, closed niladic action.
A different cap with the same ceiling fails even on an unread write.
The parser still needs independent evidence to compose actions.
These checks concern local plans and live owners. They establish no
persistent image compatibility or general support for checked methods.

## Prepared calls through selected actions

Run [deferred.py](deferred.py) from the same checkout as the two drivers.

```sh
for driver in build/bin/cod-booter build/checked/bin/cod-booter; do
    python3 -B workloads/level-2/cap-members/deferred.py "$driver"
done
```

Under CoD v0.7.1 [Deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-registration-and-execution),
[Deferred.cod](Deferred.cod) selects the receiver once. Changing its amount
before cleanup gives `9 47`. Passing the original amount by value to a
method that adds the live amount gives `9 88`. The two-input case uses an
explicit action signature. It prints `1 2` during preparation and `9 59`
afterwards. If the second argument fails, that registration never runs.

The field control uses [Replace.cod](Replace.cod) with output in each
method. Replacing the field after `defer grammar.plan.read();` gives
`9 41`. The block `defer { grammar.plan.read() }` selects the replacement
and gives `9 79`. Registering both in turn, restoring the original field
and moving the backing gives `9 79 41` at both regional widths.

Each case checks declarations, C providers, bitcode, object output and
hosted execution. The two forced moves use the linked object and the
existing movement observer. The failure controls distinguish a deferred
catch from an outer catch of the residual
[UnhandledDeferError](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#deferred-failures-and-return-state).
The checks cover the supported local calls and niladic stored selections.
They make no claim about deferred readers with independent region inputs.
