# Installation scopes

[Invoice.cod](Invoice.cod) follows the [CoD v0.8.2 callback example](https://github.com/e-wrks/cod-lang/blob/v0.8.2/docs/IdiomaticCoD.md#install-a-temporary-binding-inside-a-callback).
The callback prepares its deferred print under 81. The nested scope
prints 78. The receiver returns 81, the caller prints 73 and the deferred
print runs last with its saved 81.

Run from the bootstrap root after selfcheck.

```sh
python3 -B workloads/level-2/installation-scopes/check_scopes.py
```

The script also accepts individual driver paths. It links and executes
bitcode from each driver. Both booters additionally check declarations,
publish the C provider, write an object and execute the hosted program.
Invalid cases must diagnose the installation line without publishing output.

* [Loop body scope](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#loop-body-scope)
  applies even to an unvisited body or empty alternative. A nested full
  scope restores 73 after printing 78 on each visit. Ordinary mutations
  survive, and deferred prints registered by the loop give `73 1 0`.
* [Here callbacks](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#effect-installations-in-here-callbacks)
  follow the written braces, including when forwarded or never invoked.
  The two-visit control prints `78 81 78 82 73 82 81` through either a
  nested scope or a helper. The supplier drains the two saved arguments.
  A separately invoked delayed block with an inner scope gives `91 78 73`.
* A free group can install a binding that survives the group. Calling a
  procedure from a restricted group permits installations in the procedure's
  own scope. The checked drivers also exercise effect return and installed
  bottom callbacks. Their positive executions are outside this seed suite.
  All three drivers check the invalid installation forms.

See the [compiler decision](../../../design/CallEntry.md#installation-scope).
The seed also diagnoses the unsupported view symbol declaration before
reporting the invalid installation in that example.

## Linking deferred actions

[Once.cod](Once.cod) prints `73 95`. The callback registers a block at
its supplier. This program has no array or other operation that could
supply the runtime's site function incidentally. Test both direct object
and bitcode links. An unvisited registration can disappear when compiling
bitcode at -O1 while the emitted object still needs the function.
See [linking defer records](../../../design/Cleanup.md#linking-defer-records).

Run [deferred.py](deferred.py) from the bootstrap root after selfcheck.

```sh
python3 -B workloads/level-2/installation-scopes/deferred.py
```

The checked drivers must run the same input hosted and produce bitcode
and direct objects that link with just the normal runtime. The seed
comparison uses translated bitcode. Only after the ordinary links does
the script use [observe_defer.c](observe_defer.c) for allocation and
release checks. The observer supplies no site function.

## Which scope runs the work

CoD v0.8.2 [deferred registration and execution](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution)
distinguishes arguments prepared at registration from reads made in
a deferred block. See [defer destination and repetition](../../../design/Cleanup.md#defer-destination-and-repetition).

* A loop that registers two prints of 95 in a single-brace callback
  gives `73 95 95`. A full callback or a nested full scope drains
  before returning to the caller and gives `95 95 73`.
* In one callback a local deferred read sees 41. The supplier changes
  the binding to 43 and prints 73 before its own deferred read sees 43.
  A prepared call saves 41 even if the binding changes before cleanup.
* When the second registration fails, the catch prints 81 and the
  first registration still prints 95 once. A local drain gives
  `81 95 73` and an enclosing drain gives `81 73 95`. Each frees one
  record. Failure on the first attempt gives `81 73` and no free.
* Registration into a draining scope, a delayed read of an expired
  loop index and a supplier-delayed read of a callback parameter
  must all fail before publication.
