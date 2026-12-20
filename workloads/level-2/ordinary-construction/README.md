# Initializing a tagged key

Use the CoD booter with `--check-declarations` and `--run` at each of
`--ptr-bits 32` and `--ptr-bits 64`. These are local lexical constructions
with scalar arguments. The success cases require the compiler built from
this revision.

| Driver | Expected observation |
| --- | --- |
| [CheckFlat](CheckFlat.cod) | 9, 41, 41, 79, 4 |
| [CheckChoice](CheckChoice.cod) | 79 |
| [FlatEarly](FlatEarly.cod) | Reject the read of id before its initialization |
| [FlatOmitted](FlatOmitted.cod) | Reject completion without tag |

The first written argument sets the mark. The second observes that effect.
The constructor receives raw first and mark second. Zero fails an assertion
after writing id. Eight fails a deferred action after both writes. Both paths
keep the argument effect and leave 41 in the caller. The two results of 79
encode id 7 and tag 9 for a plain product and a sum alternative. Braces
initialize the product directly, even with id zero.

[CoD Storage § Nominal declarations and construction](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/Storage.md#nominal-declarations-and-construction)
· [Construction and acquisition](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/design/ConstructionAndAcquisition.md#make-by-ctor-and-make-by-init)

## Constructing a storage parent

The child constructor calls the direct parent on the same reserved target.
The parent must finish its deferred actions before the child reads id.
Run the same four combinations of mode and pointer width.

| Driver | Expected observation |
| --- | --- |
| [CheckParent](CheckParent.cod) | 79, 41, 41. Zero fails the parent assertion. Eight fails its deferred action. Either would divide by zero if the child continued. |
| [CheckArgument](CheckArgument.cod) | 9, 41, 41. Zero fails during argument preparation. Eight reaches the parent and fails during cleanup. |
| [CheckSlots](CheckSlots.cod) | 119, 81. Writing id or tag changes just that field, preserving depot at the start of the parent. |
| [CheckShadow](CheckShadow.cod) | 9. Calling super with 7 leaves the child's previously initialized id untouched. |
| [RejectBefore](RejectBefore.cod) | Reject the inherited read before super. |
| [RejectInstead](RejectInstead.cod) | Assigning id cannot initialize the parent. |
| [RejectQualified](RejectQualified.cod) | An ordinary qualified call cannot initialize the parent. |
| [RejectTwice](RejectTwice.cod) | Reject the second parent call. |

See [Nominal layouts](../nominal-layouts) for exclusive branches, ancestor
loans, deeper prefixes and construction through a selected type.

[CoD construction and acquisition § Initializing the storage parent of a product](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/design/ConstructionAndAcquisition.md#initializing-the-storage-parent-of-a-product)

## Reserving a regional Boolean

[RegionalBoolean.cod](RegionalBoolean.cod) puts a Boolean between other
live fields. Its argument grows the same region. The constructor writes
the field and can fail during cleanup. The pending replacement must then
leave the old selection live. At each width the program prints 91 for the
caught cleanup failure and 1 for the single argument evaluation.

Run the [cap-member checks](../cap-members/check.py) for the forced movement
control, direct assertion failure and [two configured actions](../cap-members/Configured.cod).
The local one-field Boolean initializer uses the ordinary lexical word
internally. The caller reserves one backed byte before evaluating its
argument and writes that byte only after normal completion. The constructor
must assign the single scalar argument directly and cannot otherwise
access the field. This path excludes storage parents and imported
constructors. See [CoD v0.5.2 Storage](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Storage.md#nominal-declarations-and-construction).
