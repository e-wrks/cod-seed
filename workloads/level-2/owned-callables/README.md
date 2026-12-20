# Owned callables

Run from the repository root with a matched regular build.

```sh
python3 -B workloads/level-2/owned-callables/check.py build
python3 -B workloads/level-2/owned-callables/check.py build build/checked/bin/cod-booter
```

[Source § Owned callable declarations](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Source.md#owned-callable-declarations)
and [Calls § Owned callables](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#owned-callables)
give Direct one nominal declaration. Its two calls use the body directly
and through a function value. Neither requests a singleton. The test also
links the trusted translations of these calls through aliases and re-exports.

[Storage § Read-only singleton results](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Storage.md#read-only-singleton-results)
requires a stable target within the actual live owner. Reuse checks identity
against a separate ordinary instance. A link observer counts requests on the
checked path, including across backing movement and around the mapping
operator. Region uses a regional owner parameter. Here and Override exercise
[lexical forwarding](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#forwarded-lexical-placement).
Two writable scalar slots belong to the same activation. In Override the
middle call uses the relay's own activation. Each recursion should allocate
two distinct receivers, then reuse the original one after the relay returns.

The controller test counts live cells and forces allocation failure before
first use. It also checks a full region and both release paths. On this
64-bit host the list adds eight bytes per controller, with a 32-byte cell
and one byte of graph extent per requested declaration. A lookup compares
at most one pair of defining identities per cell. Cells stay with the
controller. No process pointer or transient declaration key enters graph
storage. These tests concern live storage only.

Counted uses one imported declaration in a direct call, a function
value and a stored mapping. The explicit request and the mapping operand
must share a target. Calling the mapping again after changing the count
must see the change. The additional movement check calls both a retained
receiver alias and an ordinary instance.

[Copy](Copy.cod) declares a local procedure under Manifest. Its direct
caller prints 8 and has no reference to the singleton lookup in its object.
The complete program prints 2, 8, 2, 2. The ordinary placement and explicit
℩ request produce one creation and one reuse. Copying the selection and
calling it again need no further lookup. [Procedure](Procedure.cod)
exercises an empty cap and the unary procedure. It cannot initialize a
function value. Removing the qualifier changes that declaration to a
function with the same two results.

These procedure cases use the checked booter. Export of a qualified
functor still stops at the declaration. The trusted translator supports
the plain direct and function-value clients in this suite.
