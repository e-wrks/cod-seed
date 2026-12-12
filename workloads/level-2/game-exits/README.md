# Scoped game exits

[CoD Calls, bottom-returning here symbols](https://github.com/e-wrks/cod-lang/blob/41428c169d86c06df3b91fcd76aca331c3daf73e/spec/Calls.md#bottom-returning-here-symbols)
defines the two declarations in Exit. Aliased selects one by a new symbol
name. Selecting it supplies no active exit. Check Exit and Aliased using
both `--check-declarations` and `--run` at both pointer widths. Neither
module should print anything. BadPositional and Void reject at intake.
Bare, Perform and Value select valid identities and misuse them.

Explicit is the UInt64 control. It forwards two synchronous callbacks
through updateWorld to a separate input module. On a win the inner game
cleans up before the score 42. The outer game resumes and ends with 43.
On quit, both game scopes and the application clean up without a score.
The combined output is one number per line in this order.

```text
80
81
42
80
82
43
83
80
81
82
83
```

These explicit callbacks establish the trace for comparison with dynamic
installation. The seed reader can exercise the declaration syntax with
`--parse`. Compilation of an installed exit belongs to the booter.

## Installed exits

Run Installed at both widths and compare every line with Explicit.
InstalledInput selects `@endGame` as `@finish`. Relay has no exit names
or callback parameters. Its ordinary call carries both requirements.
Each runGame supplies its own game exit. The outer application supplies
the quit exit. Neither installation calls its body immediately.

These clients also pass declaration checking. Each slash separates two
lines of hosted output.

| Client | Output | Observation |
| --- | --- | --- |
| Captured | 80/82/42/80/81/1/83/80/81/82/83 | Each exit flips its own activation’s flag. The finalizers read the changed flags. |
| Current | 43/47 | The helper shadows 7 with 3 on the first call. Both bodies read the active rate. |
| FaultGame | 71/80/81/0/83/80/81/73/83 | The input catch handles a failing argument. The body fault crosses both later catches and reaches the application. |
| Cleanup | 80/81/82/73/83 | The inner finalizer replaces the pending return. Both score updates are skipped. |

FaultGame installs the game exit **before** entering the try that could
print 72. The body fault targets the enclosing game activation. An
ordinary callback passed inside that try would have a different failure
boundary. See [Forwarding a synchronous exit through a symbol](https://github.com/e-wrks/cod-lang/blob/41428c169d86c06df3b91fcd76aca331c3daf73e/design/SymbolicDynamicScope.md#forwarding-a-synchronous-exit-through-a-symbol).

Both commands reject MissingAlias and WrongIdentity with the canonical
`Exit.cod::@endGame`. MissingAlias also names the written `@finish`.
WrongIdentity installs a separately declared symbol with the same name
and shape. WrongReceiver requests a loan for a value offer. ReturnsNormally
would complete a bottom-returning body locally.

## Numeric game scores

Game repeats Explicit with the numeric brand `Score.cod::GameResult`.
Its two adapters forward to the live callbacks through the separately
compiled GameInput. Both pointer widths must give the full trace above.
Only the calls to print convert a score back to UInt64.

StrictForward passes the original supplier between local procedures.
Points and GameResult denote the same type. Receive accepts a score from
Give with no sibling ordinary argument to supply its type. Both clients
print 42. OtherForward changes the forwarded contract to a distinct
brand on the same backing. WrongReceive annotates the imported offer
with its plain backing. Both commands must reject both clients.

## Installed scores and argument labels

ScoreGame uses the same GameResult and gives the full Game trace.
ScoreExit names its argument `score`. ScoreInput selects that symbol as
`@finish`, renames GameResult to Points and calls
`behave @finish(points -> score)`. ScoreRelay forwards the incoming
requirements without selecting any symbol. The installation receives
`value`. BadLabel tries to use that receiver name as the argument label.
BrandLabel keeps the correct label and passes another UInt64-backed
brand. Both commands must reject each client.

To check the type-oriented spelling, replace the first exit head with
`export symbol @endGame:here (score:GameResult) -> ⊥`. The trace stays the
same. Removing `score:` from that head requires the positional call
`behave @finish(points)`. FaultInput also uses a labelled argument to
distinguish a failure before entry from a failure in the installed body.
