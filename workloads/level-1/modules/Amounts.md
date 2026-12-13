# Integer amounts at a known destination

[CoD v0.3.0, Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Source.md#numeric-inference-and-text-literals)
gives an established type precedence over a numeric default.

Check [CheckAmounts.cod](CheckAmounts.cod) with `--check-declarations`
and `--run` at both pointer widths. Expect 4200 twice. The default UInt8
cannot represent either the amount or the maximum UInt64. The driver
uses both through grouping, an alias, a scalar construction and updates.
The generic slot takes its type from the application. The imported sale
checks construction only. The local discount also reads back its payload.

For independent rejection checks, change just one site at a time.

- Write `4200:Int64` or `-1` to the imported UInt64 cents field.
  The typed value keeps its type. The negative literal is out of range.
- Replace the amount declaration with `const val amount <- 4200`.
  Without the annotation the UInt8 default applies.
- With `default UInt64`, add `val tag:UInt8 <- 255` and
  `(tag <- (256)):void`. Only the second numeral is out of range.
- Give a free function independent UInt32 and UInt64 overloads.
  Passing `7` must remain ambiguous even under `default UInt64`.
