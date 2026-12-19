# Private checked compiler

Use this directory for work on the [implementation baseline](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7851271137). It builds the private CoD compiler alongside the installed pair. The ordinary root build, installation and public libraries stay unchanged.

## Build and verify

Run from the primary checkout on the serial build lane with Git history, the pinned LLVM SDK, and the 1259b0c tools, matching libraries and native archives. Use a fresh directory.

```bash
set -euo pipefail
d=workloads/level-3/private-profile
trial=$(mktemp -d /ws/EvtWorks/cod-stages/private-profile.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/build.sh" "$trial"
bash "$d/check.sh" "$trial"
bash workloads/level-3/native-bind/verify.sh "$trial"
```

[Preparation](prepare.sh) snapshots the installation before extracting only `seed` and `booter` at [ab42fc5](https://github.com/e-wrks/cod-seed/commit/ab42fc5e934a5a11307a87476581e8ef5c9e55c8). Apply the [private pcl patch](https://github.com/e-wrks/cod-seed/blob/9656f0d467ffcec18a5bde8086ba739c455a315e/workloads/level-3/parser-backtracking/pcl.diff) before translating declaration clauses. The spelling edit applies only to this frozen set of booter and library declarations. See [v0.5.0 Source, Generic clause introducers](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Source.md#generic-clause-introducers). The [compiler patch](compiler.patch) then supplies the private sources. No earlier trial directory or intermediate compiler participates.

[Build](build.sh) compiles the trusted seed and uses it to translate the private booter. It compares both C provider files with the installation and links the matching native objects. For [outward callback cleanup](../parser-authoring/README.md#outward-callback-cleanup) it builds a private `libcod-llvm.a` from the two assembled shared LLVM sources. The installed runtime archive remains linked unchanged. The build replaces any earlier private LLVM symlink by renaming the new archive into place. The executable is `$trial/build/bin/cod-booter`. This verifies the seed-built private driver. The [declaration migration bootstrap](../generic-declaration-migration/README.md) has its own selfcheck.

[Checks](check.sh) verify the pinned inputs, then exercise declaration checking, C provider generation and hosting. Two isolated library roots share the executable. They are controls for existing coverage and remain separate from the library supplied to ordinary callers.

| Client | Library | Observation |
| --- | --- | --- |
| [Aliases](../member-origin/Aliases.cod) with [Rate](../cap-inclusion/Rate.cod) and [Other](../cap-inclusion/Other.cod) | Installed | 19 42, 19 48, 90, 19 42 |
| [Quote](../member-origin/Quote.cod) | Private | Same trace. Selecting Audit instead of Rate rejects at 14:5 and retains the 26:33 error without a provider |
| [Empty then false](../boolean-retry/EmptyThenFalse.cod) | Private | 9 20 1 0 40 0 2 0. The false result completes successfully |
| [Fresh](../shared-bind/Fresh.cod) | [Guarded parser](guarded/pcl/Boundary.cod) | 9 40 51 0 0 1 0 99 after an earlier empty miss |
| [Reader](../shared-bind/Reader.cod) | Guarded parser | Five sessions, including an empty false, a consumed success and a miss after consumption followed by fallback 60 |
| [WidthBind](../bind-widening/WidthBind.cod) | [Private Ordinary](ordinary/Provider.cod) | 42 141 400 |
| [PickBind](../bind-loan/PickBind.cod) | Private Ordinary | 50 49 49 then 50 50 49 |
| [OrdinaryFee](../bind-cap/OrdinaryFee.cod) | Private Ordinary | 42 3 141 400 3 |

The [manifest reader](../parser-authoring) uses this same compiler with a separate private library. Its replay exercises checked import signatures for supplied token procedures and scalar delivery through a guarded continuation. The [cut replay](../parser-authoring/cut#inferring-the-update) checks inferred value-place aliases and contextual integers in augmented transfers. When ordinary selection chooses a user method the private driver diagnoses the unsupported transfer before emission. The earlier guarded controls below keep their own sources.

The private Ordinary implementation now declares the argument relation in the [requirement](ordinary/Core.cod), [provider and stored field](ordinary/Provider.cod). The [previous marker](https://github.com/e-wrks/cod-seed/tree/0ad253d3b839383466fa49bd5f12b52700a1e581/workloads/level-3/bind-cap) remains in history. The guarded parser uses its own selected implementation, [scalar helper](../shared-bind/Twice.cod) and synchronous rejection boundary. Its fresh-step controls are from [7944c95](https://github.com/e-wrks/cod-seed/tree/7944c95e36458366d87329c3fd28a293fd51332b/workloads/level-3/boolean-retry/advance). Each variant runs against a copy of the private library. Nothing is installed.

## Native bind

[Native verification](../native-bind/README.md) checks the five unchanged [2396a80 inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7851271137). Concrete and Twice each produce 1150 then 750 through one imported Ordinary implementation. Decide reads the live branch condition after producer cleanup. The script checks the two distinct argument contracts, widening, writable loans, saved targets across movement, checked departures and rejected applications. See the verification record for scope and costs.

## Retained inputs

The [grammar applications](../composition/README.md), [reader sources](../action-syntax-and-pcl/grammar), [exception clients](../choice-exits), [diagnostics](../transfer-manifest/README.md) and [reference comparisons](../fixity-expressions/README.md) retain the inputs for [parser review](https://github.com/e-wrks/cod-effects/issues/10). Historical fragments, instrumented clients, negative inputs and their spelling remain as written. Some require the sibling modules, assembly or library from their original pin. The separate [scanner comparison](https://github.com/e-wrks/cod-seed/tree/9fb548494c1df4e1586af7ec5d8c6326daafd556/workloads/level-3/constraint-specificity) does not change the selected compiler.

## Reproduce earlier evidence

The [index before cleanup](https://github.com/e-wrks/cod-seed/blob/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/README.md) and [level-3 tree](https://github.com/e-wrks/cod-seed/tree/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/level-3) contain the earlier experiments and their prerequisites. Use the revision cited by each result, including the full source and sibling inputs at that revision. Run older setup scripts only in an isolated archive.

For example, the [standalone loan input](../bind-passability/Loan.cod) and [forwarding input](../action-intermediate/Forward.cod) take their Ordinary module from the [earlier staged roots](https://github.com/e-wrks/cod-seed/blob/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/level-3/bind-passability/clients.py). The [two-store caller](../scoped-unification/Both.cod) needs the [knowhow siblings](../../level-2/knowhow) and the [archived setup](https://github.com/e-wrks/cod-seed/blob/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/level-3/scoped-unification/check.py). The [five-rule grammar edits](../action-syntax-and-pcl/grammar) use the [pinned grammar assembly](https://github.com/e-wrks/cod-seed/blob/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/level-3/action-syntax-and-pcl/grammar.sh).

For an optional comparison against the [member-origin suite](https://github.com/e-wrks/cod-seed/tree/ab42fc5e934a5a11307a87476581e8ef5c9e55c8/workloads/level-3/member-origin), keep the fresh `$trial` above. This separate check builds the previous driver for the expected old failures. Only this historical comparison needs the previous patch sequence.

```bash
pin=ab42fc5e934a5a11307a87476581e8ef5c9e55c8
old=$(mktemp -d /ws/EvtWorks/cod-stages/prior-check.XXXXXXXX)
git archive "$pin" workloads/level-3 | tar -xC "$old"
ln -s "$PWD/.deps" "$PWD/build" "$old/"
mkdir "$old/results"
suite=$old/workloads/level-3/member-origin
GIT_DIR=$(git rev-parse --absolute-git-dir) GIT_WORK_TREE="$old" \
    bash "$suite/baseline.sh" "$old/results"
ln -s "$trial" "$old/results/final"
bash "$suite/replay.sh" "$old/results"
```

For a source comparison, copy `$old/results/base/booter` into a new directory and apply `$suite/compiler.patch` there with `patch -p1 --fuzz=0`. Compare the resulting booter to `$trial/booter` and the previous seed to `$trial/seed`. Exclude three old patch backups ending in `.orig`. All compiler inputs agree. The single library difference is the accepted [fresh child entry](https://github.com/e-wrks/cod-seed/tree/579ebbdb93eb4bb13dccd51eb993d763e2814bfa/workloads/level-3/boolean-retry/after-miss) in `pcl/Boundary.cod`, formerly applied separately. The consolidated build retained the 131,657,039-byte driver object .text. The archived suite matched 1,149 commands, 20 links and all 50 installation hashes. All 203 rejected provider directories remained empty.
