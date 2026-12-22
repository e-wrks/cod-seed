# One parcel, two policies

[Policy.cod](Policy.cod) passes the same mass 12 and volume 3 to both calls.
Weight selects the method returning mass. Volume selects the method
returning volume. Both ordinary operands are UInt64. The only evidence for
the policy comes from the written clause.

[CoD v0.7.3 Calls, Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/v0.7.3/spec/Calls.md#declaration-and-call-clauses)
gives `forall [P, Score[P]]` a single slot. With `forall [Score[Weight]]`
the call still requires a Weight implementation even when the body just
returns mass. There are no slots to fill in that case. The cap version
names a cap as P and keeps both scoring methods ordinary scalar functions.
See [selection](../../../design/Selection.md#explicit-policy-slots).

Run from a regular checkout after the root build and selfcheck.

```sh
python3 workloads/level-2/parcel-policy/check.py build/bin/cod-booter
python3 workloads/level-2/parcel-policy/check.py build/checked/bin/cod-booter
bash workloads/level-2/knowhow/relations/seed.sh
```

[The matrix](check.py) makes each caller its own entry. It checks
declarations, C providers, bitcode, LLVM text and hosted execution separately.
Failed compilations must give diagnostics and withhold products.

| Change | Expected observation |
| --- | --- |
| Remove the requirement and return mass | 12 12, even with a label or an unrelated procedure |
| Reverse the two implementations | 12 3 |
| Exchange only the policies at the calls, or only the bodies | 3 12 |
| Import the head, rename it, or select the short operation in an exported helper | 12 3 |
| Fix each head in a separate helper with no open slot | 12 3 |
| Omit a needed policy or implementation, supply a wrong label or kind, or duplicate evidence | Rejection |
| Call through an unconstrained P or drop the evidence for the qualified operation | Rejection |

The seed builds the first booter. Its separate relation script exercises
supported direct calls through compiled executables. Direct seed translation
of this policy example is outside its two-loan operation profile. The seed
also has a separate limit on explicit call arguments. The checked results
come from the regular booters.
