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
| [Provider](Provider.cod) | The seed and both booters must emit identical C and headers. Link the seed command with the generated wrapper for `41`. A [C observer](roundtrip.c) separately tests both endpoints, invalid input before entry and invalid output before publication. Direct booter calls returning an enum through C remain outside this check. |

The original seven negative files cover out-of-range declarations, overflow, literal truncation, signedness and nominal identity. Additional variants check typed constants before narrowing, the Int32 limits, an unrelated equal-code domain and a Boolean operand.
