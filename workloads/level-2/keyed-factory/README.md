# A factory for a set of stock labels

Run `bash workloads/level-2/keyed-factory/check.sh` after `./build.sh selfcheck`. The script checks declarations, C provider generation and hosted behavior with each installed booter. Pass a booter path to check just that stage.

[Inspect](Inspect.cod) returns 41 without using the sample. Its owner still needs a writable reference named `reuser` with a compatible target. [Check](Check.cod) supplies one. Changing its name, replacing it with a number or removing it must fail at the call. Dropping the constraint permits all four owners.

[Make](Make.cod) constructs a fresh `hash_set[K]` in the sample's owner. The supported imported factory has one input and returns the construction directly. The [sample producer](Sample.cod) prints its invocation once. At a 96-byte backing limit it either throws first (71) or returns normally and reaches allocation failure (51). With room for the set the caller reads an empty set (41). [Use](Use.cod) keeps an outer set live while constructing another in a shorter-lived owner.

[Exact](Exact.cod) and [Folded](Folded.cod) select the same factory as `scan`. Neither selects the constructor. They agree on the hash and disagree on whether `a1` finds `A1`. Each rebinds the root after construction and grows the set. Only the original manager receives the retired buckets. [Forward](Forward.cod) selects an equality that would fail if it ran on either table. [Fault](Fault.cod) selects it at construction and catches the failure at lookup. [First](First.cod) and the reversed run each print four 41s across the two table owners' pointer widths.

See [Structural roots on general owners](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/design/RegionalOwnership.md#structural-roots-on-general-owners) and [Selecting key operations](https://github.com/e-wrks/cod-lang/blob/f5ef0d1/spec/libraries/Collections.md#selecting-key-operations). These cases cover named regional roots. The seed bootstraps the compiler. Its translator does not execute these structural factory signatures.
