# Diagnostics at a rejected use

Run from the repository root after `./build.sh selfcheck`.

```sh
workloads/level-2/diagnostics/check.sh build/bin/cod-booter
workloads/level-2/diagnostics/check.sh build/checked/bin/cod-booter
```

[check.sh](check.sh) runs unchanged clients before changing private copies of their sources. It checks declaration and provider diagnostics, the absence of generated files on rejection, and the first hosted error. For standalone recovery it appends a second function returning an incompatible typed literal. The two errors must survive together even when they come from different checks.

| Caller | Distinguishing observation |
| --- | --- |
| [Mixed](../bin-keys/Mixed.cod), [OtherQuery](../bin-keys/OtherQuery.cod) | Expect Bin at parameter 2 even when the generic body ignores the key. Move the bad argument to position 1 in Mixed. Rename both brands through a second module. The notes must still identify Bin.cod and Replica.cod separately. |
| [WrongNominal](../bin-keys/WrongNominal.cod) | Point at the returned Other and show the required Code and both defining modules. |
| [Snapshot](../container-counts/Snapshot.cod), [Visibility](../container-membership/Visibility.cod) | Make only the relay a function. The inventory selects a procedure despite the caller supplying the required symbol. The same relay still works on dictionaries or trees with function implementations. |
| [CheckAmounts](../../level-1/modules/CheckAmounts.cod) | A grouped Int64 literal cannot satisfy a UInt64 return. The parentheses leave no further operation to check. |
| [Join](../path-resolution/Join.cod), [Expired](../argument-defaults/Expired.cod) | Removing the catch requires IOException handling. Expired already has a separate custody error at the deferred read. |
| [CheckPolicy](../path-resolution/check-scopes.sh) | A nested scope can assign an outer local or provide a result on every normal path. Returning a value on only one branch leaves a missing result. |

The standalone status distinguishes a completed rejection (1) from a rejection with checks still pending (8). The latter includes unfinished bodies after borrowed argument or result errors, uncompleted operations after a checked departure or custody error, and pending generic bodies during recovery. The hosted command stops at its first error. The four-error variant of Mixed must report 5:23, 6:13, 7:12 and 9:33 in order. A cap of two keeps the first two. The corresponding terminal conditional accounts for both branches at a cap of two and exits with status 1.

A failed initializer cannot supply a value to a branch or a second binding. The tests follow that dependency through two locals and separately check a shadowed name and an independent statement after a full scope. The alias cases select two names for each brand, change the written assertions and repeat through a re-export. Sending the bad spelling to `b` first must still identify parameter 2. The expected type has no unique local alias in that call. See also [borrowed argument checks](../argument-defaults/loans.sh) and v0.4.0 [Argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults) and [Visibility and family identity](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Modules.md#visibility-and-family-identity).

[receivers.sh](receivers.sh) also runs the seed parser. With no prefix, `export` or `default export`, a former-order readonly method costs one report. A limit of two must retain the next independent declaration and the corrected order at the first method.
