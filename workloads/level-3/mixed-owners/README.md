# Mixed owners in a returned action

[Invoke.cod](Invoke.cod) binds a reader in g. The two trees x and y fix E and F at the factory call. The first invocation supplies L through a tree in a and the second names d explicitly. The program writes to three original cells after both calls. The two results must still identify their respective input trees.

| Observation | Expected |
| --- | --- |
| First and second fresh components | Initially 17 and 53, finally 19 and 53 |
| Second and third components of both results | Initially 31 and 43, finally 37 and 47 |
| Printed lines | 19, 53, 37, 47 |
| Unused producer promising only an output exchange | Reject at return b, component 2 requires F and uses E |

The [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7815718983) uses the [private invocation contract](https://github.com/e-wrks/cod-lang/blob/153992d34e121506a3c9257fb26959fb15ce1bb7/spec/Calls.md#owners-bound-at-action-invocation) with [#82 declaration syntax](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers). The action support remains experimental.

## Replay

From the primary Linux x86-64 checkout with its existing SDK and 1259b0c runtime, reserve a single private build lane. Use an empty directory.

```sh
set -eu
h=workloads/level-3/mixed-owners
work=$(mktemp -d /ws/EvtWorks/cod-stages/mixed-owners.XXXXXXXX)
bash "$h/prepare.sh" "$work"
bash "$h/verify.sh" "$work"
```

The drivers use private output directories. Remove the chosen work directory after its last consumer finishes. The installed compiler, libraries and historical fixtures remain unchanged.

## Three different checks

1. [c8775a6](../generic-declaration-migration/README.md) builds the supported seed and first booter. Changing only the declaration introducers in [TwoExtra](../action-factory-owners/TwoExtra.cod), [Local](../action-factory-owners/Local.cod) and [Case](../action-factory-owners/Case.cod) reaches reader code 20 at 10:20, 13:20 and 8:27. The private view argument is outside this grammar.
2. [assemble.sh](assemble.sh) reconstructs the [4cda96e private factory sources](../action-factory-owners/README.md) in the original patch order. [universal.py](universal.py) adjusts three context lines in the c8775a6 reader patch and applies the same rule to the private inner clause and view symbol paths. Both private builds use this seed and the same private library. The seed translates the compiler. It cannot read TwoExtra itself, stopping at 10:20. The combined booter reads the signature but stops on the second additional fixed role at 10:5. Local stops at 13:5. Case correctly rejects at 11:5. An all-fresh Triple with the same trees already prints the four expected lines.
3. [compiler.patch](compiler.patch) changes only the private operand checker and lowering. [check.py](check.py) checks declarations, C providers and native hosting. It gives every provider request a fresh directory and checks both files on success and no files on rejection. [earlier.sh](earlier.sh) runs the prior suites in disposable copies, retaining call suffixes, declaration widths and the earlier expectations except for the two newly admitted controls. It also reruns the earlier movement checks.

## Where the identities live

A scoped signature distinguishes its receiver, fresh invocation binders and other fixed declarations before comparing names. The two fixed substitutions follow the first distinct uses in the immutable input and result types. Matching reconstructs the declaration keys, including repeated uses. Each declaration can have its own private spelling and order. A factory receives obligations for the actual fixed owners. The existing three-pair equations retain them until the ordinary inputs have established their owners, even when the action arrives first. Output checks introduce no fresh roles.

[Forward.cod](Forward.cod) names G twice in different scopes. The helper's first argument supplies caller E. The combined checker correctly rejected the return but printed G twice. The corrective check reports required G and supplied E even after renaming the helper's G. Changing the promise to E succeeds. An independent later mismatch stays visible in checking and provider generation.

A concrete method can serve a narrower local contract. Every fresh public role must map to an open method role. A fixed store can restrict a readonly method role. Two such roles may receive the same actual. Mapping from the public owner to a single private role initially rejected the five partitions where E and F coincide. Mapping each private parameter to its public role preserves both the split and shared cases. A method requiring one role for two independent stores still fails. Each invocation checks the fixed actuals against the borrowed components before checking explicit arguments for the fresh roles.

## Shared receiver and view

[Local](../action-factory-owners/Local.cod) checks the binding without invoking it. [LocalRun](LocalRun.cod) adds a real call and reads both cells. It uses the linked Tree layout from the earlier [Roots caller](../action-invocation-labels/Roots.cod). Adding the same view-producing function to Local's one-scalar record instead reaches the separate lexical-record layout limit in checking.

The first binding correction admitted the call but the linked program exited 139. Its entry received the raw controller for G, then installed a borrowed view descriptor over the same word. Reading a tree from that component relied on the controller. An independent private method role worked with the same input. The final checker distinguishes the direct controller on a placed receiver from the storage view associated with an ordinary loan. The existing view setup therefore leaves the receiver word alone, and lowering cannot take that word as a descriptor. The invocation still passes the same locator and controller.

[moves.sh](moves.sh) links the existing relocation observer at 32 and 64 bits for the affected regions. Invoke observes four moves at each width. LocalRun grows g before invocation and again after the return, changes the original tree, and reads the new value through the returned view. Each local run observes two moves, of which one crosses the observer's 1 MiB threshold. Both print 41.

## Coverage and cost

The focused trial checks 125 inputs per command, 38 acceptances and 87 rejections including diagnostic cap variants. It exercises both ordinary loan orders, the action first, a private permutation, explicit and inferred calls, forwarding, equal and distinct owners, stale input and a method requiring stronger access. The 64 promises for the unread producer admit only L,E,F. Separately, the working invocation ran on all 15 partitions of G,E,F and the first L. The 960 equality comparisons in the design note are a model. The compiler runs here vary one dimension at a time.

The earlier owner and factory drivers matched 148 and 134 cases per command respectively on each private build. The generator retains the intentional historical stops on the combined build. C providers and headers for both private compilers matched the supported stage. These private builds use seed translation and unoptimized LLVM compilation. They do not establish self-hosting of the private compiler.

On this Linux x86-64 build the compiler object's text grew from 128,970,335 to 129,064,607 bytes (+94,272). The three variants for declarations, calls and named selections each use four words of payload, already available in the checked evidence. No additional runtime field or hidden argument is required. The ordinary argument loop reserves six words for pending equations and two result temporaries in place of four scalar temporaries. Scoped comparisons add two six-word substitution maps. Each key reconstruction examines up to three input and three output positions, with at most three fresh binders. These are source-level bounds, not measured stack sizes or a throughput claim.

This profile remains local to a named unary view action with the earlier common-entry proof. It retains two fixed identities beyond G and at most three outstanding pairs. It requires independent evidence for fixed owners. There is no new inference from a result, search over private permutations, owner-set syntax, field support or ranking change. The rejected prior forms and newly tested limits are compiler observations, not language restrictions.
