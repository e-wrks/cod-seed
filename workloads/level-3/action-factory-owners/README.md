# A fixed owner in a returned action

[Case.cod](Case.cod) is the 13-line [#77 reproducer](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7810946796). Fix G to red and call the promised action with Before set to blue. The caller can provide `Roots[blue,red]`. The delivered reader requires `Roots[red,U]`. No selection of U makes the first component agree.

The private baseline [cea486d](../action-factory-results/README.md) accepts this unused producer, generates a provider and prints 41. Only the independent print executes. The trial checks the delivery under [draft #72 b39dc50, Calls § Public binder names on an action result](https://github.com/e-wrks/cod-lang/blob/b39dc5055f821b1993e49d88b861a5574538b61a/spec/Calls.md#public-binder-names-on-an-action-result) and [Parameter unification § Separate the scopes](https://github.com/e-wrks/cod-lang/blob/fcfac877a6a91abfb54c28e50233bd06a566aeee/design/ParameterUnification.md#L235).

## Comparison

The earlier checker paired Before with G and G with U, then checked that each fresh binder occurred in some pair. That allowed an annotation to conceal the mismatch. [compiler.patch](compiler.patch) reads both existing invocation lists first. It classifies a role by its resolved declaration, including when two binders have the same spelling.

* A fresh input role corresponds only to a fresh role on the other side. Existing owner equations check repeated uses and preserve independence.
* A fixed role retains its established identity. For a receiver role, use the value's placement so a returned action can cross a helper with a differently named receiver parameter. Ordinary argument checking still verifies the actual placement.
* Each result component must agree under the established correspondence. No result creates a new equation. Only exposed invocation roles participate in public name and position inference.

## Observations

| Producer change | Result on the private trial |
| --- | --- |
| Original `Roots[G,U]` | Reject at 11:5. The note at 9:8 requires Before in input role 1. The note at the return identifies G. |
| Substitute `Roots[U,G]` in both places on b | Accept, including a private rename of the fresh role. The independent print gives 41. |
| Use the separately anchored E in place of G | Reject the fixed owner disagreement, including with the fixed position first. Keeping E in both signatures succeeds. |
| Change only the output | Identify the first changed component. A consistent permutation of fresh variables still works under a declared result. |
| Reverse two returns and omit the result | A fixed versus fresh or G versus E disagreement still fails. Only genuine differences between corresponding public names or positions suggest declaring the result. |
| Save both all-fresh readers before invoking either | Hosted and linked runs reach 5 → 7 → 18 and 5 → 16 → 18. The observer records two moves. |

**Forwarding mattered.** Comparing just the declaration sites of fixed roles rejected a valid helper. In `through_loan` in [check.py](check.py), the outer producer knows E, the helper calls that role F, and the ordinary argument x establishes F = E. Keeping only the receiver substitution fixed the receiver-only relay but still rejected this call. The final driver retains the extra identity on the checked contract. At a call it checks the equation against the ordinary owner evidence after both inputs are known. Neither argument order gets to grant authority. It substitutes the checked owner on the returned action before the next delivery. Giving both declarations the same spelling changes neither the passing nor the failing calls.

The previous and corrected drivers matched 87 and 148 focused observations per command respectively, including intended stops. The trial adds output, recovery and forwarding cases. The 13-line producer test exercises checking, independent of whether a concrete mixed reader can be invoked. The earlier 134 factory observations also matched. The all-fresh reader with separate contexts retained 16 and 28. Its relocation control gave 7 and 16 with six moves at each affected regional width.

## Cost and coverage

The pinned unoptimized Linux x86-64 compiler object's text grew from 128,866,559 to 128,941,615 bytes (+75,056). Each checked scoped signature prepares one extra three-slot binder list to identify its fixed roles. Each comparison reuses its two existing lists and three-pair equations. Membership scans at most three slots. The additional owner occupies one word of the existing callable evidence variant, which already has a four-word alternative. The trial leaves executable descriptors, result destinations and runtime dispatch unchanged.

[TwoExtra.cod](TwoExtra.cod) needs independent E and F in addition to receiver G. The private checker has room for one other fixed identity and one such pending equation per call. It reports the profile limit at the producer's parameter at 10:5. The prior build accepted that declaration. Repeating E or using E and G succeeds. Generalizing this representation would require retaining a substitution for each additional fixed role and checking all their actuals across forwarding. This limit is specific to the trial. It imposes no proposed language restriction.

## Replay

Use the existing 1259b0c tools and SDK from the Linux x86-64 primary checkout. Set `work` to a new private build directory. Run the builds serially. The historical invocation-labels patch is needed as source only. The same build script applies the last two private patches in successive source copies. All three builds compare the generated C provider and header against the primary build.

```bash
set -eu
ulimit -s 65536
l=workloads/level-3
h=$l/action-factory-results
k=$l/action-factory-owners
mkdir "$work"
work=$(realpath "$work")
export TMPDIR=$work
bash "$l/integer-zero/build.sh" "$work/prior"
mkdir "$work/labels"
cp -R "$work/prior/source" "$work/labels/"
patch -s -d "$work/labels/source" --batch --fuzz=0 -p1 < "$l/action-invocation-labels/compiler.patch"
seed="$work/prior/build/bin/cod-seed"
bash "$h/build.sh" "$work/labels" "$work/base" "$seed"
mkdir "$work/patch"
cp "$h/build.sh" "$k/compiler.patch" "$work/patch/"
bash "$work/patch/build.sh" "$work/base" "$work/trial" "$seed"
base="$work/base/build/bin/cod-booter"
tool="$work/trial/build/bin/cod-booter"
python3 "$k/check.py" "$base" --baseline
python3 "$k/check.py" "$tool"
bash "$k/opposite.sh" "$base"
bash "$k/opposite.sh" "$tool"
python3 "$h/check.py" "$tool"
bash "$h/moves.sh" "$tool"
bash "$h/earlier.sh" "$tool"
size -A "$work/base/build/driver.o" "$work/trial/build/driver.o" | grep '^.text '
```

[check.py](check.py) runs declaration checking, C provider generation and hosting. Rejections require a failure at the expected source site with no provider output. The baseline checks reproduce the former acceptances and name diagnostics. The corrective checks also test later independent errors with caps, exchanged output dependencies and three-role views. In the mixed triple the fixed owner occupies the second view slot. The remaining two roles still occupy public positions 1 and 2.

[opposite.diff](opposite.diff) adapts the all-fresh Pick caller. It saves opposite selections, changes the step sizes to 2 and 11, then grows the receiver owner. Both selections expose Work, TreeOwner, Src. The first call supplies two positional owners, the second only TreeOwner by name. [opposite.sh](opposite.sh) checks the two cursor paths and the actual relocations in a linked executable. The older movement control varies just the affected regional widths.

## Separate local limit

[Local.cod](Local.cod) removes the factory entirely. A direct action binding to the concrete receiver still stops at 13:5, even before invocation. Making both roles fresh in the action and method gives 41. The local binding path needs to relate the regional g in the annotation to the method's receiver G. Its view-role lookup expects owner parameters and its method correspondence checks fresh pairs. The factory comparison cannot establish that local proof. A broader local implementation would have to carry the fixed receiver substitution through method binding and invocation while leaving only U exposed to the caller. This experiment preserves that limit.
