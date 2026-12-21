# CoD booter

The [command entry](cod/__main__.cod) loads the selected source, checks it, and emits a native object, verified bitcode, diagnostic LLVM text or a C provider interface. Hosted mode compiles bitcode and the provider with Clang at `-O1`, links the runtime and runs the program. The C++ seed can build this compiler from its CoD sources.

| Directory | Responsibility |
| --- | --- |
| [cod/](cod/) | CoD implementation of the frontend, module graph, semantic checks, lowering and driver. |
| [library/](library/) | CoD library modules seen by both compilers under the build prefix’s `lib/cod/`. |
| [native/](native/) | Booter-specific adapters for its generated C provider API. |
| [shared/](shared/) | Common region storage and runtime, LLVM C binding implementation, and C interfaces consumed by the compiler stages. |

Use the [root build instructions](../README.md#build-on-linux-x86-64) to produce the seed-built or checked compiler. For bootstrapping history and the implementation design at extraction, see the [source milestone](https://github.com/complyue/cod-project/tree/5989eb8864ab6f2341bbdd2f76903ae8298856ad/applications/cod-booter). The [language specification](https://github.com/e-wrks/cod-lang/tree/v0.3.0/spec) defines program behavior.

The implementation notes cover the [module graph and checks](docs/ModuleGraph.md), [C providers and LLVM](docs/LLVMInterop.md), and [compiler pipeline](docs/CompilerPipeline.md). Sections about future tools describe planning.
