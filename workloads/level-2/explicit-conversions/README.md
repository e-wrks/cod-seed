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
