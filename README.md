# CoD seed and booter

The C++ seed translates trusted CoD source into LLVM IR and C provider declarations. It builds the first CoD-written booter. That booter checks its own source and builds a successor that can run CoD programs.

## Build on Linux x86-64

From a clone with Git symlinks enabled, run the following commands at the repository root. The host needs Bash, GNU Make 4.3 or newer, curl, tar with bzip2, sha256sum and flock.

```sh
./build.sh
./build.sh selfcheck
```

The first command builds `build/bin/cod-seed`. The seed translates the booter to one LLVM module in `build/first/driver.bc`. Clang compiles the bitcode and the build links `build/bin/cod-booter`. The second command checks the complete booter source and emits one object directly to `build/second/driver.o`. It compares the generated C provider source and header across stages and links `build/checked/bin/cod-booter`. The provider and runtime objects stay separate from the drivers.

The first build downloads a pinned micromamba executable and installs an explicit list of conda-forge binary artifacts under `.deps/`. Each package is identified by URL and SHA-256. Subsequent builds reuse that prefix. The installer only unpacks and links the listed packages. Build products and dependencies are ignored by Git. [Binary package list](booter/toolchain/linux-64.explicit)

### Inspect the generated LLVM IR

Run `./build.sh bootstrap-ir` to request both text files, or request just one target.

| Target | Source of the LLVM IR |
| --- | --- |
| `./build.sh build/first/driver.ll` | The pinned LLVM disassembler reads the retained seed bitcode. |
| `./build.sh build/second/driver.ll` | The first booter checks and lowers its source again, then prints the verified module before native emission. |

The ordinary builds skip both dumps. The second dump takes a separate compiler run and holds the printed module in memory. Neither dump is a link input. For a smaller example, export one program or run the [output check](workloads/level-1/bootstrap-output.sh) after selfcheck.

```sh
build/bin/cod-booter --emit-llvm workloads/level-1/counted-range.cod build/range.ll
bash workloads/level-1/bootstrap-output.sh
```

## Run a workload

After the selfcheck, run the [two CoD grammar examples](workloads/README.md#writing-a-grammar-with-pcl) from the repository root.

```sh
bash workloads/pcl.sh
```

The command uses the regular first booter, Python 3 and GNU patch. To use the successor, run `bash workloads/pcl.sh build build/checked/bin/cod-booter`. The first reader shows how changing rules affects a manifest. The second learns operators, recovers from errors and prints the resulting trees. The [stored expression rule](workloads/level-3/stored-expression-rule/README.md) remains a separate persistence check.

## Sources

| Directory | Contents |
| --- | --- |
| [seed/](seed/) | C++20 bootstrap translator. |
| [booter/](booter/) | CoD compiler, its bundled library, and its native providers. |
| [booter/shared/](booter/shared/) | Shared runtime, LLVM bridge and C headers. The relative `seed/shared` symlink points here. |
| [workloads/](workloads/) | Graded compiler-validation sources with their associated native observers. |

The language specification and release history are maintained in [e-wrks/cod-lang](https://github.com/e-wrks/cod-lang). The initial source extraction is pinned to [5989eb88](https://github.com/complyue/cod-project/tree/5989eb8864ab6f2341bbdd2f76903ae8298856ad). Bootstrap milestones are published as [GitHub releases](https://github.com/e-wrks/cod-seed/releases).
