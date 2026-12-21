# Enum codes and typed numeric conversions

After `./build.sh selfcheck`, run `bash workloads/level-2/explicit-conversions/check.sh`
from the repository root. To check one booter, pass its path as the argument.
The script links and runs each positive program through the seed. It checks
declarations and hosted results through each selected booter. The negative
checks exercise the booter, with two additional enum controls in the seed.

## Enum codes

[CoD v0.4.0 typed enum domains](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#typed-enum-domains)
give a member its declared backing in a by-value context. [Codes](codes/__main__.cod)
reads LF as 10 and checks the same code through a readonly loan. Local priorities
compare by their UInt8 codes. The signed alias retains −1. The reverse conversion
accepts member 3 and catches `TypeAssertionFailedError` for code 4. A literal 259
must fail before it can narrow to 3. A different backing, another enum and
arithmetic on the unprojected member each have a separate rejection check.

The compiler uses these projections to compare owner requirements, distinguish
incoming symbols in action types and index the seen options. The settings
control supplies all five known options together, repeats the last option,
then replaces the duplicate with an unknown spelling.

## Typed values

For every ordered pair of UInt8, UInt32, UInt64, Int64, Float32 and Float64,
the script passes a typed 7 or 7.0 to a function, explicitly converts its
parameter and compares the result with a value written in the destination
type. All 36 programs must print 41. The four implicit matrices move the type
change to argument passing, return, annotated local initialization and
reassignment. Each admits the six
identities and nine widenings in [CoD v0.4.0 numeric conversions](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Storage.md#numeric-conversions).
The remaining 21 pairs in each matrix must fail even though 7 fits.
A writable reference keeps its exact target type at binding and at a call.
With a UInt64 default the UInt8 and UInt64 overloads pick UInt8 for a typed
byte and UInt64 for bare 256. Bare 7 remains ambiguous under the
[CoD v0.4.0 literal rules](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#numeric-inference-and-text-literals).

| Program | Observation |
| --- | --- |
| [Exact](exact/__main__.cod) | Each read prints 11 once and cleanup prints 12 once. Only 255.0 updates the byte. For 255.5, 256.0 and −1.0 the catch prints 13 and the destination remains 41. |
| [Range](range/__main__.cod) | Values on either side of the integer limits distinguish a successful result from the four catches. |
| [Finite](finite/__main__.cod) | Signed and unsigned bounds, fractions, negative zero, infinities and NaN exercise integer conversion from Float64. |
| [Rounding](rounding/__main__.cod) | 4611686293305294849 rounds to 4611686568183201792 directly through Float32. Going through Float64 first gives 4611686018427387904. |
| [Read](read/__main__.cod) | Three readonly loans retain their original values. |
| [Stores](stores/__main__.cod) | The UInt32 maximum survives widening to Float64 in a local and a field. A counted read runs once. A negative Float32 and a byte stored through a Float32 reference retain their values. |
| [Mixed](mixed/__main__.cod) | Arithmetic, comparisons, initialization and assignment consume the converted values. |

The script also checks overload specificity, an incomparable pair and a
mutable target that cannot widen. The [literal typing rule](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#numeric-inference-and-text-literals)
rejects `16777217:Float32`. Converting the typed UInt64 value instead gives
16777216. The booter checks this invalid literal. The seed assumes valid input.

## Numerals at calls and transfers

CoD v0.7.1 [Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#numeric-inference-and-text-literals) keeps a bare numeral open while matching candidates. [Storage § Numeric conversions](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Storage.md#numeric-conversions) governs the later widening of a typed value.

Run the [focused comparison](context/check.py) after selfcheck.

```sh
python3 -B workloads/level-2/explicit-conversions/context/check.py
```

[The caller](context/__main__.cod) sets a Float32 default and passes 16777217.0 to a Float64 parameter. The first twelve observations all give 16777217, including a labelled argument, the declared return, an annotated local, plain and augmented transfers, arithmetic with a typed peer and a field initializer. The final three give 16777216. The earlier inferred local and explicitly typed Float32 already rounded, so widening preserves their stored value.

The runner also changes declaration order and the default, including a renamed import. With both floating parameters the decimal 16777217.0 admits rounding at either width and leaves a tie. The integer 16777217 is exact only at Float64. The floating range control uses 1e50, beyond the compiler's finite Float32 range. The seed observations cover translation and linked results. The booters additionally check rejection, including failed provider, object and bitcode publication.

### Declared results and function tails

Under CoD v0.7.1 [Establishing a callable result](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/ResultsAndCleanup.md#establishing-a-callable-result) and [Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#numeric-inference-and-text-literals), the declared result supplies the context for a bare numeral in a function's final expression.

```cod
using symbol "std:io" @print;
default Float32;
func price() -> Float64 { 16777217.0 }
behave @print(price():UInt64);
```

The same runner expects 16777217 with or without an explicit return, through parentheses and through a renamed import. An inferred local, a Float32 annotation and a separate double-braced scope each round first and give 16777216. The integer controls compare bare and explicit returns of 42 and -0 at UInt8 and the largest UInt64. The checked cases also exercise range errors, prior types, branding and void completion.
