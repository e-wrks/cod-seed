# From checked bitcode to a production compiler

A [counted range](../workloads/level-1/counted-range.cod) should run once
when hosted. Emitting the same program for a later launch must never run
its entry during compilation. A compiler inspecting the emitted LLVM text
should see the module that was handed to Clang.

[CoD v0.7.1 entry and lifetime](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#entry-and-lifetime) ·
[Package roots](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Modules.md#project-roots-and-entry-files) ·
[Launch and completion](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Concurrency.md#launch-and-completion)

## Current bootstrap

Build the CoD driver as one verified LLVM bitcode module per stage.
The [Makefile](../Makefile) takes the first driver and C provider pair
from the trusted C++ seed. The first booter checks its own source and
emits the successor's bitcode and provider pair. Compare the generated
headers before linking the successor. Selfcheck also compares the generated
provider sources. Inspect LLVM text on demand from
the retained bitcode. Keep standalone object emission available for
clients needing it.

Use the matching Clang at `-O1` for the drivers and the hosted program.
[Issue 8](https://github.com/e-wrks/cod-seed/issues/8) records the size
benefit and the differing costs for small programs and a parser client.
A smaller successor alone does not predict time to the first user result.
Check [bootstrap output](../workloads/level-1/bootstrap-output.sh), a
checked successor and actual hosted output separately. Keep one practical
bootstrap mode while those trade-offs hold.

The [earlier build](https://github.com/e-wrks/cod-seed/blob/72ccdcfc85a6c6861dbc505a1f1e92f8f67974b9/Makefile#L67-L100)
emitted the checked successor as an object directly. The
[comparison in issue 8](https://github.com/e-wrks/cod-seed/issues/8)
reported an 85.5% smaller successor with bitcode and `-O1`. A separate
comparison held the first driver fixed and changed application emission.
Shared-host medians included linking, execution and cleanup.

| Client | Direct object | Bitcode and `-O0` | Bitcode and `-O1` |
| --- | ---: | ---: | ---: |
| Counted range | 75 ms | 89 ms | 94 ms |
| Booleans | 139 ms | 140 ms | 152 ms |
| pcl Keyword | 3,174 ms | 1,325 ms | 1,734 ms |

Keyword's `-O0` executable occupied 1,260,552 bytes against 128,728 at
`-O1`. These observations explain the starting choice. Measure cold and
cached production builds separately before tuning the two commands.

[Whole-program expansion](ExecutionPreparation.md#sharing-native-bodies)
is acceptable for bounded cases. Preserve call-path checks and all
observable effects whether bodies are shared or expanded. Use deep and
branching graphs to compare artifact size and compile and run costs when
deciding whether to change this. Never expand a recursive cycle indefinitely.

## Agreed production direction

The [production roadmap](https://github.com/e-wrks/cod-lang/blob/main/design/ProductionCompilerRoadmap.md#building-from-lean-4)
starts with a separate Lean seed. The comparisons below describe the
production commands. They add no command to this repository. Follow the
[current engineering decisions](https://github.com/e-wrks/cod/blob/main/design/README.md)
when working on production.

* **Entries.** Build `cod` and `cfe` together on one compiler. `cod` runs
  the host program immediately. `cfe` saves an executable without running
  it. Start both with [verified bitcode and Clang at O1](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ProductionCompilerRoadmap.md#two-commands-from-the-first-milestone).
  Further optimization modes and cross-builds belong to `cfe`.
* **Module worlds.** From the first milestone, both commands must
  [forbid module identity](ModuleWorlds.md#no-module-identity) and
  [exclude cross-module semantics by type](ModuleWorlds.md#no-cross-module-semantics).
  Resolve availability in the module world. Compare concrete nominal
  types by their UUIDs alone, including across separately built packages.
  Keep the selection route outside semantic checking, [execution preparation,
  lowering and code generation](ExecutionPreparation.md#lowering-checked-operations),
  including when reusing package data. Compare the reader and synchronous
  capture examples with the [production boundary](https://github.com/e-wrks/cod/blob/main/design/ModuleWorlds.md#end-the-distinction-at-world-formation).
  Preserve distinct checked interpretations in the fused world.
* **Physical layout.** Both commands must [restrict layout inputs by type](BackingAndConstruction.md#inputs-to-layout-selection)
  from the first milestone. Use the substituted representation, target
  ABI, actual placement and relevant backing widths. Keep availability
  outside layout selection, including when reusing a compiled interface.
* **Managed references.** From the first milestone of `e-wrks/cod`,
  [forbid address-to-offset conversion](OwnerRelativeReferences.md#no-address-to-offset-conversion)
  in both `cod` and `cfe`, across build modes. Compare the named array copy
  example with the [production rule](https://github.com/e-wrks/cod/blob/main/design/Ownership.md#no-early-managed-address).
  Only an immediate read or write can use a resolved payload address. Keep
  [target identity](OwnerRelativeReferences.md#reference-identity-and-absent-targets)
  and [offset construction](OwnerRelativeReferences.md#sources-of-managed-offsets)
  on checked selections through lowering and emission.
* **Correctness before CoD 2.0.** Do not develop or enable optimizations
  based on escape analysis for either command. Compare the [bootstrap rule](README.md#correctness-during-bootstrap)
  and [live slot example](OwnerRelativeReferences.md#managed-targets-before-cod-20)
  with the [production restriction](https://github.com/e-wrks/cod/blob/main/design/Ownership.md#before-cod-20). Keep one reference convention across build modes.
* **Source.** Keep the booter's handwritten parser. Adopt
  [pcl for production](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ProductionCompilerRoadmap.md#the-production-parser)
  with its own sources initially. Use one session for combinators and
  ordinary CoD code. Start with a lexical grammar graph. Use owned regional
  storage when it must outlive that scope. Measure construction and parsing
  separately before persisting the grammar. Require module-dependent
  grouping, original byte spans, useful recovery and failed compilation
  of damaged files. In [the two vocabulary clients](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ProductionCompilerRoadmap.md#one-expression-two-imports),
  `2 ⊗ 3 + 4` must give 14 or 10 according to the selected fixity. Token
  recognition alone cannot distinguish these clients.
* **Reuse.** [Select sources first](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ProductionCompilerRoadmap.md#package-cache).
  Rebuild active and manual packages from current source without caching
  them. Both commands can share one current DBMR of intermediates per
  managed Git package under `~/.cache/cod/`. A local uncommitted billing
  rate of 44 must override a cached 42. Check revision, dependencies,
  interpretation, toolchain, grammar and relevant target options before
  reuse. Treat incompatible or incomplete images as misses. Start with
  whole-package regeneration and [immutable publication](StoredGraphs.md).
  The exact contents and eviction policy remain open.
* **Parallelism.** Plan [multiple LLVM modules and explicit dependencies](https://github.com/e-wrks/cod-lang/blob/98eb71d6051c69c68f7037bd344d4540ea48d3a3/design/ProductionCompilerRoadmap.md#bootstrap-output-and-production-parallelism)
  independently of source-file boundaries. Start serially. Parallel
  self-compilation waits for real swarm support. A go launch requires
  an actual swarm, a dedicated OS thread and fresh TLS. The main process
  owns the swarm and children borrow it. Keep swarm resources tied to that
  live instance. Typed channels carry eligible ordinary regions. Preserve
  completion through cleanup. The transport implementation remains open.
* **Reservation profiling.** The [production plan](BackingGrowth.md#future-production-reservation-profiling)
  associates each initial reservation with a source site in the artifact.
  Aggregate observations across activations while keeping live owners
  separate. A site override changes the initial size only. Evaluate the
  written inputs once and preserve the hard limit. Keep idle retention
  separate from [live growth](BackingAndConstruction.md#growth-replacement-and-release).

<a id="extraction-boundary"></a>

## Production greenfield development

The [production plan](https://github.com/e-wrks/cod-lang/blob/main/design/ProductionCompilerRoadmap.md#production-greenfield-development) retires extraction of the booter. The broad bootstrap review has ended. Existing examples, costs and coverage limits remain available for comparison.

The C++ seed builds the CoD booter, which checks its own source and builds a successor. These results belong to `cod-seed`. Preserve the workloads that demonstrate them.

The [production bootstrap](https://github.com/e-wrks/cod/blob/main/design/Bootstrap.md) starts from Lean 4. A new seed translates the trusted CoD sources of `cod` and `cfe`. Neither compiler here is required. The production compiler must demonstrate its own checks, immediate and saved execution, and eventually independent self-hosting. The limited Lean seed stays independently rebuildable.

Use [production engineering decisions](https://github.com/e-wrks/cod/blob/main/design/README.md) for `cod` and `cfe`. The [bootstrap topic list](README.md#starting-the-production-compiler) can reveal gaps in coverage. It cannot confer authority on an implementation choice.
