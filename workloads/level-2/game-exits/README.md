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
