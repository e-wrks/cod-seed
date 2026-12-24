# Nested sum payloads and fresh reader arguments

[Scoped.cod](Scoped.cod) fills two rows of a capture table. The slot at
row 0 must survive both writes. Interpret a controller by adding 40 to
its site and an owner word by reading the site unchanged. The expected
trace from [the caller](__main__.cod) is **17 41 59**, including when
each payload is named before the write.

[Nested.cod](Nested.cod) removes the array and uses a writable formal.
[Token.cod](Token.cod) passes a freshly constructed delimiter to
`mark_delimiter` from [TokenBuffer.cod](../../../booter/cod/syntax/TokenBuffer.cod).
Closing, first and past must give **41 11 19**.

[Reader.cod](Reader.cod) lends a fresh alternative to a readonly
formal. The [replay](check.py) keeps the declaration and its meaning
when selecting the same reader directly or by re-export. A populated
slot gives **41** and both fieldless spellings give **91**. The
three-owner version also mixes named and fresh inputs. A scalar
overload on the result selects the UInt64 method. The tests check
shadowing, a different sum with the same field, incorrect field names
and types, and writes to readonly targets. The fresh writable argument
and the overloaded sum reader record current compiler limits.

From the repository root after `./build.sh` and `./build.sh selfcheck`, run

```sh
python3 -B workloads/level-2/sum-arguments/check.py build/bin/cod-seed
python3 -B workloads/level-2/sum-arguments/check.py build/bin/cod-booter
python3 -B workloads/level-2/sum-arguments/check.py build/checked/bin/cod-booter
```

The trusted seed translates the positive inputs. Each booter checks
declarations, generates the C provider, emits bitcode and an object,
and runs hosted. The script also links each emitted artifact separately
with Clang at `-O1`. Refusals must be located and leave no output.

See CoD v0.8.2 [nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Storage.md#nominal-declarations-and-construction),
[argument binding](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Calls.md#argument-binding-and-defaults)
and [declaration identities](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Modules.md#declaration-identities).
