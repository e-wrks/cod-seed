# One comparison through two module paths

[CoD v0.7.0 Modules, declaration identities](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Modules.md#declaration-identities)
and [Calls, sharing an operation](https://github.com/e-wrks/cod-lang/blob/v0.7.0/spec/Calls.md#sharing-an-operation-by-using)
govern these callers. Build from the repository root with the normal SDK and
a writable build directory.

```sh
ulimit -s 65536
./build.sh selfcheck
cmp build/first/cod_providers.c build/second/cod_providers.c
cmp build/first/cod_providers.h build/second/cod_providers.h
python3 -B workloads/level-2/declaration-identities/check.py build/bin/cod-booter seed
python3 -B workloads/level-2/declaration-identities/check.py build/checked/bin/cod-booter
```

* [Weight.cod](Weight.cod) orders the same parcels as its definition even
  when the caller selects volume. The test repeats the call with the
  qualified name and with only the head selected. Reversing the definitions
  cannot turn weight into volume. Selecting both as one short name is an error.
* [Freight.cod](Freight.cod) shares the comparison and adds a surcharge.
  The shared and original selections agree even when both arrive renamed
  through a relay. The test covers one earlier unary head with its parameter
  passed unchanged. A different argument, missing evidence or a new body for
  the shared requirement must fail.
* [client.cod](client.cod) selects the same type and rate directly and
  through [desk.cod](desk.cod). [Member.cod](Member.cod) repeats a type
  application through two paths. Replacing its family with an identically
  written independent declaration or changing only its argument breaks the call.

Each booter checks declarations, emits providers and hosts the commands.
Rejections must leave the provider directory empty. The optional `seed`
argument also translates and links supported valid inputs with the trusted
translator. Only the booters check invalid programs.

Declaration UUIDs identify definitions inside the resolved source graph.
The compiler keeps selection permissions and interpretation separately.
The tests exercise the observable bindings. They assume no equality of
private compiler IDs between independent builds or edited source graphs.
Durable region tags have their own compatibility checks. The compiler
does not use the public random generator to assign declaration IDs.
