# CoD seed and booter

The C++ seed translates trusted CoD source into LLVM IR and C provider declarations. It builds the first CoD-written booter. That booter checks its own source and builds a successor that can run CoD programs.

The [production build](https://github.com/e-wrks/cod/blob/main/design/Bootstrap.md) starts with a separate seed written in Lean 4. This repository preserves the earlier tools, workloads and evidence. Neither tool is needed to build production.

## Build on Linux x86-64

From a clone with Git symlinks enabled, run the following commands at the repository root. The host needs Bash, GNU Make 4.3 or newer, curl, tar with bzip2, sha256sum and flock.

```sh
./build.sh
./build.sh selfcheck
```

The first command builds `build/bin/cod-seed`. The seed translates the booter to one LLVM module in `build/first/driver.bc`. The first booter checks the complete booter source and emits `build/second/driver.bc` during selfcheck. Both stages compile their module with the pinned Clang at `-O1` and link separate provider and runtime objects. Selfcheck compares the generated C provider source and header across stages. The resulting drivers are `build/bin/cod-booter` and `build/checked/bin/cod-booter`.

The first build downloads a pinned micromamba executable and installs an explicit list of conda-forge binary artifacts under `.deps/`. Each package is identified by URL and SHA-256. Subsequent builds reuse that prefix. The installer only unpacks and links the listed packages. Build products and dependencies are ignored by Git. [Binary package list](booter/toolchain/linux-64.explicit)

### Inspect the generated LLVM IR

Run `./build.sh bootstrap-ir` to request both text files, or request just one target.

| Target | Source of the LLVM IR |
| --- | --- |
| `./build.sh build/first/driver.ll` | The pinned LLVM disassembler reads the retained seed bitcode. |
| `./build.sh build/second/driver.ll` | The pinned LLVM disassembler reads the retained checked bitcode. |

Ordinary builds skip both dumps. Each dump reads the same module used for native compilation. For a smaller example, export one program or run the [output check](workloads/level-1/bootstrap-output.sh) after selfcheck.

```sh
build/bin/cod-booter --emit-bc workloads/level-1/counted-range.cod build/range.bc
build/bin/cod-booter --emit-llvm workloads/level-1/counted-range.cod build/range.ll
bash workloads/level-1/bootstrap-output.sh
```

## Run a workload

`cod-booter --run SOURCE [NATIVE_INPUT] [-- ARGUMENTS...]` stages verified bitcode and a C provider in a temporary directory. One Clang command uses `-O1` for the program and any C sources and links the runtime archive. The booter removes the staged files after execution or failure. Regular builds use the bundled Clang. A `CC` override must accept that LLVM bitcode and the Clang options. The standalone `cod-booter SOURCE OUTPUT` command still emits an object directly. See [#8](https://github.com/e-wrks/cod-seed/issues/8) for the comparison.

After the selfcheck, run the [two CoD grammar examples](workloads/README.md#writing-a-grammar-with-pcl) from the repository root.

```sh
bash workloads/pcl.sh
```

The command uses the regular first booter, Python 3 and GNU patch. To use the successor, run `bash workloads/pcl.sh build build/checked/bin/cod-booter`. The first reader shows how changing rules affects a manifest. The second learns operators, recovers from errors and prints the resulting trees. The [stored expression rule](workloads/level-3/stored-expression-rule/README.md) remains a separate persistence check.

## Sources

| Directory | Contents |
| --- | --- |
| [design/](design/README.md) | Engineering decisions shared by the seed and booter. |
| [seed/](seed/) | C++20 bootstrap translator. |
| [booter/](booter/) | CoD compiler, its bundled library, and its native providers. |
| [booter/shared/](booter/shared/) | Shared runtime, LLVM bridge and C headers. The relative `seed/shared` symlink points here. |
| [workloads/](workloads/) | Graded compiler-validation sources with their associated native observers. |

The language specification and release history are maintained in [e-wrks/cod-lang](https://github.com/e-wrks/cod-lang). The initial source extraction is pinned to [5989eb88](https://github.com/complyue/cod-project/tree/5989eb8864ab6f2341bbdd2f76903ae8298856ad). Bootstrap milestones are published as [GitHub releases](https://github.com/e-wrks/cod-seed/releases).
