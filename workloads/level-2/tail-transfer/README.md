# Cleanup at a continuation

The [relay](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/design/ExceptionControl.md#cleanup-before-a-continuation)
distinguishes call preparation, cleanup and entry. See [Explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/spec/ResultsAndCleanup.md#explicit-tail-transfer)
and [Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/c4f6aaf536adbeb35b9870224290439e82a8a620/spec/Calls.md#incoming-bindings-and-checked-departures).

Run the drivers with `build/checked/bin/cod-booter --check-declarations`
and `build/checked/bin/cod-booter --run`.

- [Ordinary](Ordinary.cod) calls the supplier under mode 2. Its result
  is 22 before cleanup. The empty pattern matches the prepared result
  and replaces it with 99 for either value of bypass.
- [Returning](Returning.cod) prints 42, 8 and 7. The bare test matches
  a normal return and replaces 19 with 41. An earlier defer observes 41.
  Both the empty pattern and the bare test match natural void completion.
- [Unsupplied](Unsupplied.cod) omits both installations. The
  callback needs a supply at the call, so the command must reject.
