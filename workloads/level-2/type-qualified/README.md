# Type-qualified tariff methods

A carrier publishes a minimum price before it has an order. These small
modules distinguish method selection from constructing or borrowing a parcel.
See [type-qualified methods and C3](https://github.com/e-wrks/cod-lang/blob/4853d582f7c89c488d4cea065dbfb95de9fbb6fd/spec/Calls.md#type-qualified-methods).

Run from this directory with a matching booter and library. Repeat at 32 and
64 pointer bits. Use both commands for rejection cases too.

```sh
cod-booter --ptr-bits 32 --check-declarations Inherited.cod
cod-booter --ptr-bits 32 --run Inherited.cod
```

| Entry | Expected observation |
| --- | --- |
| Parents | A later type alias supplies the first parent. |
| Local | Two qualified function calls give 100, then a procedure prints 130. |
| Client | The free minimum gives 99. The required instance member gives 41 for each input width. The qualified minimum gives 100. |
| Inherited | 30, 2, 30, 2, 2, 100. Switching the direct parents changes the first method. Aliases and singleton inheritance preserve it. |
| Diamond | 200. Peak supplies the method before the shared base, even though Handling comes first. |
| Separate | 30, 2. A join with independent families can exist while the two branches are used directly. |
| Departure | 41. The selected implementation fails its bounds check before the assignment completes. |

Cycle, Repeated, DirectOrder and Opposite reject invalid parent orders even
when unused. Duplicate declares the same method through a synonym. Marker
tries to declare the exact qualification marker as an infix operator.
NoFallback and Absent each lack an implementation in the required family.
Kind and BadProc call a procedure from a function. BadProc has a later
function available in the same order.

EmptyCommon rejects the demand on line 9. The qualifier note resolves
`Published` to this module's `Combined`. The two further notes refer to the
introductions on lines 7 and 8. A shared ancestor without a method cannot
supply a common family.
