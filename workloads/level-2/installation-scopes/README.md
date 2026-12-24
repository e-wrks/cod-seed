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

## Definite scalar effect supply

[Units.cod](Units.cod) prints `73 73`. Changing the installation of
`@tax` in the true arm to a replacement of `@units` with 78 gives
`73 78`. An incoming 65 should be unnecessary in both programs.
Removing the initial 73 in the second program leaves a missing path.
The checked drivers must reject that caller. See CoD v0.8.2
[incoming bindings](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#incoming-bindings-and-checked-departures)
and [effect supply at joins](../../../design/CallEntry.md#effect-supply-at-joins).

Run [supply.py](supply.py) with the same driver paths after selfcheck.

```sh
python3 -B workloads/level-2/installation-scopes/supply.py
```

* A wildcard can install 78 and resume the case scan. Both Boolean
  arms read 78 and the following read also sees 78. A full scope
  restores its own incoming bindings before the scan resumes.
* When the operand of the installation throws, the handler and the
  following read still see 73. A pending return reaches the cleanup
  even if it cannot reach the following read.
* Insert a deferred block reading `@units` immediately after the
  prepared call in Invoice, then install 79 after the caller prints 73.
  A supplier drain gives `78 81 73 79 81`. A local callback drain gives
  `78 81 81 81 73`. The checked drivers also compare caller and entry
  defaults at a single call site. The seed does not translate these
  defaults or check the missing-supply controls.
* At both a loop and a callback, fail each registration in turn.
  Normal execution gives `91 78 78`, the first failure gives `86 91`,
  and the second gives `86 91 73`. Omitting 73 must fail checking
  because an earlier action may still be pending. See
  [effect supply during cleanup](../../../design/Cleanup.md#effect-supply-during-cleanup).

## Actions registered during cleanup

Run the same [supply controls](supply.py) for a block and a prepared
call to a helper. If `finally` registers either action during a return,
the next statement cannot supply it. Under an incoming 65, the continuing
path prints 91 and drains under 78. The return path drains under 65,
then the outer caller prints 65. Both checked drivers must reject the
same program without the incoming binding. Exercise a pending failure,
break and case scan as well.

A pending return that already has 82 can leave the continuing path to
install 78. The result is `91 78 82`. If the cleanup itself installs
78 after registration on both paths, expect `91 78 78`. See
[effect supply during cleanup](../../../design/Cleanup.md#effect-supply-during-cleanup).
The seed comparison omits the two scans that require a nonterminal
`fallthrough` inside a protected arm.

### Pending actions at control destinations

After the root build and selfcheck run

```sh
python3 -B workloads/level-2/installation-scopes/pending.py \
  build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
```

[The controls](pending.py) follow one successful registration to its
[owning drain](../../../design/Cleanup.md#pending-actions-across-control-transfers).
A finalizer that installs 78 supplies both a pending return and the
continuing path. A subsequent installation of 82 changes only the latter.
Calling with false then true prints `91 82 78`. A scan reaches the next
case arm after cleanup. A break can reach an installation after the case.
The trusted seed omits the two protected scans outside its profile.

The [loop cases](../../../design/CallEntry.md#effect-supply-on-loop-edges)
keep prepared arguments immediate and check delayed reads and helper
calls under the surviving installation. The allocation observer also
checks how many records the drain releases. For two visits with a common
finalizer expect `91 78 78` on success, `86 91` on first refusal and
`86 91 78` on second refusal. With the installation on success alone,
the earlier action on the second refusal needs incoming supply. Changing
the handler to install 82 gives `91 82` instead.

The [authored cursor](../array-size-iteration/Custom.cod) prints 10 at
construction, 20 at the test, 30 at element selection and 40 at advance.
A failed advance or later test or selection after registration can skip
the normal installation. The same body ending in a break never calls
advance. With two registrations before that break and a handler supplying
82, failure of the second attempt prints `10 20 30 91 82`.

## Availability and the active binding

[bindings.py](bindings.py) uses the [same supply proof](../../../design/CallEntry.md#binding-availability-and-activation)
for the current symbol at a use or at the drain of a successfully registered
action. Compare the two calls to `demo`, first with false and then with true.
Moving a deferred write to `@cell` across the conditional installation must
preserve `59 41 17 59`. An installed null pointer has a binding. Omitting the
installation on one path leaves an unsatisfied requirement.

The word tests force backing movement with the [existing observer](../../level-3/fixity-expressions/observe_move.c).
Each call runs with two elements and again with 1,048,576. A write to
`@cell` selected before the right operand installs `b` must update `a`
and leave `b` current, giving `59 41 41` per call. A later argument
reinstalls the symbol, updates both words and grows storage. The borrowed
reader sees `59 73`. The value reader keeps `17 41`. Compare ordinary
and regional callers of the same reader in both orders. The two restoration
cases use fixed storage on the seed, so the tests check their output and
record no movement there.

In the booter pointer cases, the same word supplies a lexical pointer.
Clearing the pointer in the present arm leaves the arm's selected word
available after growth. Expect `59 91` per call for the selected word
and the subsequent null arm. The seed comparison covers pointer presence
without a binding in the present arm.

For the same named method, `perform @step()` must observe the rate saved
by the active installation (17 or 41). `behave @step()` uses 59 each time.
The caller must see 59 again after replay. Recursive entries check that
separate activations at one source location give 41 then 17.

See CoD v0.8.2 [procedure call forms](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#procedure-call-forms),
[incoming bindings](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#incoming-bindings-and-checked-departures)
and [deferred execution](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/ResultsAndCleanup.md#deferred-registration-and-execution).
Run from the bootstrap root after selfcheck.

```sh
python3 -B workloads/level-2/installation-scopes/bindings.py \
    build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
```
