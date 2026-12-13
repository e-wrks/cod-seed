# Borrow a stock scan as a bin code

[Storage, String-backed opaque brands](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/Storage.md#string-backed-opaque-brands)
defines the two explicit conversions. [AsciiKeys.cod](AsciiKeys.cod) uses
the [warehouse scanner’s ASCII rule](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/design/CollectionsAndBuiltinContainers.md#one-spelling-two-key-types).
The scanner borrows the original text, including every byte after a zero.
The helpers receive ordinary Strings after explicit conversion.

Check each driver with `--check-declarations` and `--run`, at both
`--ptr-bits 32` and `--ptr-bits 64`.

| Driver | Output | Observation |
| --- | --- | --- |
| [RoundTrip](RoundTrip.cod) | 41 twice | A forward synonym names the brand, whose backing is also a synonym. A second construction has identical bytes and a different target. The saved loan still selects the first after rebinding and growth. |
| [CheckScan](CheckScan.cod) | 41 twice | A renamed imported brand round-trips. ASCII case folds through a zero byte, and Ä and ä stay distinct. The second operand replaces the field and grows the region. The first operand keeps the previous spelling. A later scalar operand grows the other region. The caught bounds failure leaves 120 in the result. |
| [CStringCheck](CStringCheck.cod) | 41, 5 | The embedded zero triggers the ordinary CString assertion failure. The other spelling occupies five bytes. |
| [Order](Order.cod) | 1, 41, 1, 2, 41, 1, 2, 42, 3, 43 | Each reached operand runs once. The first two identity tests depart at different inputs. The last byte lookup loses its second operand before entry and keeps 43. |

To force backing movement, link with the existing
[move observer](../../level-3/fixity-expressions/observe_move.c) and
`-Wl,--wrap=mremap`. Expect one movement marker before each 41 in
RoundTrip and two before each 41 in CheckScan.

Both commands must reject [OtherCode](OtherCode.cod) at the direct
conversion between brands, [Implicit](Implicit.cod) at the String
parameter, [NoTransfer](NoTransfer.cod) at the bits transfer and
[Escape](Escape.cod) at the return from a local region.

These checks cover fixed brand loans and imported scalar queries.
The scanner explicitly selects its comparison helpers. Construction of
a collection with the brand’s own hash, equality and retained key is a
separate [collection requirement](https://github.com/e-wrks/cod-lang/blob/0871cf38ffc80ae18aad4edef10ef40d41c1752d/spec/libraries/Collections.md#selecting-key-operations).
