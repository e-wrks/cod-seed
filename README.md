# CoD seed and booter

The C++ seed translates trusted CoD source into LLVM IR and C provider declarations. It builds the first CoD-written booter. That booter checks its own source and builds a successor that can run CoD programs.

## Build on Linux x86-64

From a clone with Git symlinks enabled, run the following commands at the repository root. The host needs Bash, GNU Make 4.3 or newer, curl, tar with bzip2, sha256sum and flock.

```sh
./build.sh
./build.sh selfcheck
```

The first command produces `build/bin/cod-seed` and `build/bin/cod-booter`. The second checks the complete booter source, emits its native object and C providers, compares the provider source and header across stages, and links `build/checked/bin/cod-booter`.

The first build downloads a pinned micromamba executable and installs an explicit list of conda-forge binary artifacts under `.deps/`. Each package is identified by URL and SHA-256. Subsequent builds reuse that prefix. The installer only unpacks and links the listed packages. Build products and dependencies are ignored by Git. [Binary package list](booter/toolchain/linux-64.explicit)

## Run a workload

The `pcl.cod` workload publishes stored expression rules and an ordered choice, reopens both grammars readonly and parses into independent AST owners. Run it in a fresh directory because the program creates its own grammar images.

```sh
repo=$PWD
run_dir=$(mktemp -d)
(cd "$run_dir" && "$repo/build/checked/bin/cod-booter" --run \
    "$repo/workloads/level-3/stored-expression-rule/__main__.cod")
```

Expect `101 105 202 400 300 41` twice for the stored expression rule, followed by `101 111 202` twice for ordered choice. Each grammar runs at both owner pointer widths. [Workload and expected results](workloads/level-3/stored-expression-rule/README.md)

## Sources

| Directory | Contents |
| --- | --- |
| [seed/](seed/) | C++20 bootstrap translator. |
| [booter/](booter/) | CoD compiler, its bundled library, and its native providers. |
| [booter/shared/](booter/shared/) | Shared runtime, LLVM bridge and C headers. The relative `seed/shared` symlink points here. |
| [workloads/](workloads/) | Graded compiler-validation sources with their associated native observers. |

The language specification and release history are maintained in [e-wrks/cod-lang](https://github.com/e-wrks/cod-lang). The initial source extraction is pinned to [5989eb88](https://github.com/complyue/cod-project/tree/5989eb8864ab6f2341bbdd2f76903ae8298856ad). Bootstrap milestones are published as [GitHub releases](https://github.com/e-wrks/cod-seed/releases).
