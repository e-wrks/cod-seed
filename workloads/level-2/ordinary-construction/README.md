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
