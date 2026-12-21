# Calling through a receiving relay

[Bill](Bill.cod) exports `price`. [Relay](Relay.cod) imports it as
`amount` and publishes that selection. The [caller](__main__.cod) uses
the published view as `fee`. Both regular booters print **41**.

Run after the [regular bootstrap](../../../../README.md).

```sh
python3 -B workloads/level-1/modules/reexport/check.py build/bin/cod-booter
python3 -B workloads/level-1/modules/reexport/check.py build/checked/bin/cod-booter
```

The same inputs go through declaration checking, C provider generation,
object emission, bitcode emission and hosting. Rejection must leave all
output paths empty. The trusted seed builds the first booter. Translating
this particular client directly with the seed stops at the call (3:15).

* A subsequent `using` keeps the relay's interpretation. A further
  `import` selects the client's receiving interpretation. Named,
  default and complete selectors exercise the same scalar body.
* Only the import permits a local override. A client with a replacement
  and a source selection of the original reads **99** and **41**.
  Calling the predecessor and adding one gives **42**.
* The current scalar path cannot publish the replacement or propagate it
  to a second receiving alias. Check these limits in both orders. The
  original entry would give a wrong answer there. A private helper in
  the original body works through a source-preserving relay. Reusing
  that body under another interpretation stops at the import.
  The same profile limit applies to `return n + 1:UInt64`, which
  gives **42** through the source selection. A local override can
  select its own addition directly.

See v0.7.1 Modules [Public selectors](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#public-selectors)
and [Visibility and family identity](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#visibility-and-family-identity).
