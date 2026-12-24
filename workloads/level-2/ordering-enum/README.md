# Ordering cases and checked integer inputs

Run `bash workloads/level-2/ordering-enum/check.sh` from the repository root after `./build.sh selfcheck`. The script uses the default pointer width. It translates and links each shared command with the seed, then checks declarations, emits providers and runs the command with each installed booter. The booter checks also require diagnostics and no provider output for rejected sources.

## Cases

[CoD v0.4.0 typed enum domains](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#typed-enum-domains) and [case heads and control](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#case-heads-and-control) govern these examples. [Order.cod](Order.cod) uses the three signed codes of [Ordering](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Ordering.md#public-module) and adds the test alias `Before = LT`.

- [The original caller](__main__.cod) prints `41 1 2 3 42 1 71`. The same result must survive a local comparison, a local binding of the imported result and renamed imports. A constant GT picks the third arm every time.
- A successful guard on Before takes precedence over LT. A false guard continues to LT. Repeating the alias cannot cover GT. A guarded GT alone leaves the case incomplete. [The live-place control](../../level-1/enum-case.cod) prints `22 11`.
- [Compare](Compare.cod) uses the actual library Ordering and the [procedure implementation](../knowhow/equality/ProcRate.cod). Both booters must print one `11` from cmp and then `41` from the selected arm.

## Decode

| Command | Expected observations |
| --- | --- |
| [Decode](Decode.cod) | Reading −1, 0, 1 and 255 as Int64 gives `1 2 3 71`. The successful first case and the catch each observe one read. Check both local and imported readers, a local result, and Int8 with 4 as the miss. |
| [Advance](Advance.cod) | For UInt32 and UInt64 inputs, 3 succeeds. Both 4 and 259 leave 41 intact. A full scope runs cleanup once before the handler. Discarding the result still checks membership. Output is `3 41 41 41 71`. |
| [Words](Words.cod) | The local and imported Int32 domains accept both endpoints, the −1 alias and the automatic zero. The same low bits on positive 4294967295 fail. Int32 −1 passes through Ordering. Positive 255 and both directions of the signed −1 versus unsigned all-ones test fail. Output is `40 41 42 43 71 1 72 73 74`. |
| [Provider](Provider.cod) | The seed and both booters must emit identical C and headers. Link the seed command with the generated wrapper for `41`. A [C observer](roundtrip.c) separately tests both endpoints, invalid input before entry and invalid output before publication. See [Native calls and entries](#native-calls-and-entries) for linked booter objects. |

The original seven negative files cover out-of-range declarations, overflow, literal truncation, signedness and nominal identity. Additional variants check typed constants before narrowing, the Int32 limits, an unrelated equal-code domain and a Boolean operand.

## Native calls and entries

Run `bash workloads/level-2/ordering-enum/native.sh` from the repository root after `./build.sh selfcheck`. The [driver](native.sh) checks [v0.4.0 typed enum domains](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#typed-enum-domains) and [native declarations and scalar results](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/NativeInterop.md#declarations-and-scalar-results). It compares both generated provider files byte for byte, links each seed translation and each booter object with the C implementation, and repeats each command with `--run`.

| Path | Required observation |
| --- | --- |
| One enum parameter, UInt64 result | C reads −1 and returns 41. Int32 and Int64 raw inputs give the same result. |
| No parameters, one enum result | A CoD wrapper returns the original domain. The caller recognizes Negative and prints 41. |
| [Roundtrip](Provider.cod) | Again and Negative name one value. Sending either signed endpoint also preserves the code. Local and imported domains and a renamed operation from another module all give 41. |
| Wrong domain | An unrelated enum with identical codes fails as an argument or a return type. No object or provider is produced. |
| [Signed and unsigned bytes](Bytes.cod) | Before is LT. The [C implementation](bytes.c) receives −1 and 255 from the same eight bits. Its reply selects LT and prints 41. |
| [C entry](Entry.cod) | The [C caller](entry.c) sends the two bytes in the other direction. It receives −1 for marker 255 and 1 for marker 0. Input 9 leaves the destination at 41. |

The Mark trials use Int8, Int32 and Int64 backings. The [C observer](roundtrip.c) calls the generated adapter directly. Input 9 misses the domain before provider entry. Input zero makes the provider return 9. On a separate invocation the provider writes a valid temporary and reports transport failure. Both failures leave the output at 41. The linked CoD commands also exercise both departures, requiring status 70 and no ordinary output. The adapter owns membership checks and publishes a reply only after successful transport and validation.

The signed byte carries its extension at each C argument. Its successful reply is sign-extended when read into the compiler's word representation. The adjacent UInt8 is zero-extended. These tests cover enums and ordinary scalar controls. They leave the separate raw Int8 and Int64 result profiles unchanged.

## Borrowed subjects and enum domains

Run [borrowed.py](borrowed.py) from the repository root after `./build.sh selfcheck`.

```sh
for driver in build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
do
    python3 -B workloads/level-2/ordering-enum/borrowed.py "$driver"
done
```

Under [CoD v0.8.2 typed enum domains](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#typed-enum-domains)
and [case control](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Source.md#case-heads-and-control),
the type determines the available patterns and the subject determines what a resumed scan reads.
Exercise the declaration beside its caller, selected directly and selected through a re-export.

* The two procedures using the same `Tone` print `41 41`. Selecting the type alone still gives
  access to its pattern domain. Test a typed numeral, a grouped numeral, a wider integer,
  and subjects produced by `if`, `case`, `try` and a full scope.
* In [Delivery](../../level-1/enum-case.cod), a declining guard changes the live subject.
  Expect `22 11` with the writable formal and `22 22` after grouping only the first subject.
* A guard that declines, an arm that falls through and a second spelling for an already covered code
  cannot complete value coverage. Check the missing result even in an uncalled procedure.
  Also reject missing members, invalid guards, a different enum with the same codes and the
  out-of-domain assertion `257:Tone` before narrowing.

Each booter checks declarations, emits a provider, emits bitcode and an object, and runs the program.
Rejections must leave no output. Link both artifacts independently and check each trace.
The trusted seed translates the positive inputs for a separate bitcode link.
The present pointer control uses the enum beside the caller. A selected enum pointer declaration
still stops at the binding before case checking in this profile.
