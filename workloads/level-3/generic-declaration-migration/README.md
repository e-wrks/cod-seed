# Generic declaration migration

CoD v0.5.2 [Source § Generic clause introducers](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Source.md#generic-clause-introducers) and [Calls § Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#declaration-and-call-clauses) govern this comparison. Introduce declaration parameters and requirements with `∀[…]` or `forall […]`. Keep `where […]` on calls. The word `forall` remains available as a name.

## Regular bootstrap

After the root build and selfcheck, run the existing caller matrix directly against both compiler generations.

```sh
ulimit -s 65536
python3 -B workloads/level-3/generic-declaration-migration/check.py "$PWD"
bash workloads/level-2/call-clauses/check.sh build/checked/bin/cod-booter
```

The regular bootstrap reads its own sources. The matrix checks parsing, translation, provider output, diagnostics and execution separately. [Identity.cod](Identity.cod) exercises the explicit value substitution below. [Loan.cod](Loan.cod) exercises inferred and explicit owner arguments on an executable identity function. [Indexed.cod](Indexed.cod) uses an array named `forall`. The tests also check public labels, nested declarations, requirement-only clauses, later errors and the absence of rejected provider files.

### Explicit value calls

Under CoD v0.7.1 [Calls § Declaration and call clauses](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Calls.md#declaration-and-call-clauses) and [Source § Numeric inference and text literals](https://github.com/e-wrks/cod-lang/blob/v0.7.1/spec/Source.md#numeric-inference-and-text-literals), the call fixes T before the bare operand needs a numeric default.

```cod
func identity(x:T) -> T ∀[T] { return x }
val answer <- identity(42) where [UInt64]
```

Both booters print 42. The same call works with `forall [T]`, with the binder named in `where [UInt64 -> T]`, and with a typed local. A typed UInt8 widens to the supplied UInt64. Changing the body to `return x + x` gives 84. With two inputs the selected return gives 43 or 47. The tests keep the unchanged source alongside those edits.

An adjacent `-0` gives 0. A negative nonzero integer fails at the call. For `where [UInt8]`, 256 fails the range check while 255 reaches a separate unsupported specialization at the call. Without a clause or other evidence a bare 42 defaults to Int64 and reaches that profile limit too. With a typed UInt64 the inferred call executes on both booters and in a seed-linked program. The trusted translator still reports its explicit call argument limit for the written clauses.

### Applied declarations

[Dictionary.cod](Dictionary.cod) inserts A and B, then updates A and reads the dictionary length. Either declaration of the bundled method produces 2.

```cod
export const func dict[K,V].len() -> UInt64 ∀[K,V] { return index_length(self.index) }
```

Writing `forall [K,V]` gives the other spelling. Removing it leaves `UInt64 [K,V]`. The seed points at the bracket, and each booter points at UInt64 and reports an invalid type application. The check edits a private copy of the real library, including a newline or a comment before the bracket. It verifies the diagnostics through the importing client.

## Historical staged replay

Use [the pre-switch tree](https://github.com/e-wrks/cod-seed/tree/9656f0d/workloads/level-3/generic-declaration-migration) for the earlier [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7814441306) below. It has its own frozen sources and test edits.

Use a new directory on the bootstrap host with the repository's pinned SDK already available. Run one bootstrap at a time. From the primary checkout run

```sh
set -eu
here=$PWD/workloads/level-3/generic-declaration-migration
work=$(mktemp -d /ws/EvtWorks/cod-stages/clauses.XXXXXXXX)
export TMPDIR=$work
ulimit -s 65536
bash "$here/stage.sh" "$work/src"
(cd "$work/src" && ./build.sh && ./build.sh selfcheck)
bash "$here/verify.sh" "$work/src"
```

For the additional application comparison, supply the paper examples as the second argument to verify.sh. This requires GHC with Megaparsec 9.8.3 available in its package database. Extract the examples before running verification.

```sh
git -C ../cod-effects archive 3a216d650ad85b4903732c9e2be8f623d2ae66b0 papers/examples | tar -xC "$work"
bash "$here/verify.sh" "$work/src" "$work/papers/examples"
```

The [composition driver](../composition/check.sh) also reads 16e6c8e through the primary repository's Git directory. It compares the limits, copy and reorder edits for configured, mixed and static choices, then checks the reversed choice and changed argument. It applies the migration to its temporary copies of the archived inputs. No checked-out historical source changes.

For just the new caller matrix use `python3 "$here/check.py" "$work/src"`. To compare the limits with the earlier 1259b0c installation while available, run `python3 "$here/check.py" --previous "$PWD"` from the primary checkout. This control uses the earlier declaration spelling and its own matching library. Remove the private directory once its last consumer finishes.

## Staging boundary

At the time of this comparison both installed compilers resolved their library links into the primary source tree. [stage.sh](stage.sh) extracts [4cda96e](https://github.com/e-wrks/cod-seed/tree/4cda96e0a89bdddc385badd6aa0a0f591efba3e4) in a fresh directory and checks the SDK pin. Each stage then builds against its own tree. No installation step is needed.

- [readers.patch](readers.patch) changes the actual readers before translation. The seed handles U+2200 as punctuation. The CoD lexer recognizes its three UTF-8 bytes as one token. Both retain the identifier token for the word. In a clause position the reader consumes the introducer after the signature or applied head has consumed its own arguments. The existing binder and requirement nodes feed checking and lowering. The invocation reader retains `where`. The diagnostic changes are confined to the compiler.
- [bootstrap.py](bootstrap.py) migrates the pinned compiler and library sources, including the new reader declarations. These trees contain 4,974 and 403 declaration sites respectively and no explicit call suffixes. The selfcheck reads the resulting Unicode declarations directly.
- [inputs.py](inputs.py) migrates the active workloads, driver edits and documentation examples in the archive. It uses `forall[` in column-sensitive inputs to keep the original byte offsets. It preserves explicit calls including the indexed and returned-callable cases, changes the driver edits that generate declarations, and retains intentional negatives. Its level-3 list excludes the independent private compiler comparisons. These scripts are specific to the pinned input trees. Neither compiler runs a source conversion on user input.

## Historical evidence and limits

[check.py](check.py) checks parsing, declaration checking, provider generation and execution separately. Each failed provider attempt gets an empty output directory and must leave it empty. Malformed cases include a second invalid declaration, with both sites checked in order. The one-error cap reports incomplete coverage. The two-error cap preserves both diagnostics. Syntax recovery is tested against a later syntax error. The existing diagnostics suite independently exercises semantic recovery. A syntax stop still prevents later semantic checks. A separate limit applies to type resolution. An invalid UInt64 application on len stops before a later function’s return-type mismatch. Resuming at a nested head can also repeat the misplaced-word diagnostic in the vendor requirement. The negative control requires its exact location in both readers.

| Caller | Observations |
| --- | --- |
| [Loan](Loan.cod) | Both booters print 42 with an inferred owner, `where [here]` and `where [here -> O]`, including when the function is named forall. Seed-linked inferred calls print 42. |
| [Indexed](Indexed.cod) | A local named forall supplies `forall[i]` and prints 41 in all three executions. A type named forall also retains its own type arguments in a return signature. |
| [Identity](Identity.cod) | Both spellings parse. The exact unsuffixed 42 reaches operand checking code 1 at 2:15 in declarations and providers. A typed UInt64 with inference or a label passes both. Hosting stops at the generic call at 3:15 for all three. The seed translates and runs the inferred typed call, but reports its explicit-call translation limit for the other two. |
| [Nested](Nested.cod) | A lexical procedure with its own owner clause passes declaration and provider checks. The seed requires an independent fixed signature for translation. Hosting stops at 3:5 with lowering code 1. |
| [Dictionary](Dictionary.cod) | Both booters run the actual constructor, updates and length method. Direct seed translation stops at specialization requiring a selected knowhow operation. |
| Requirements and selection | The price overloads print 41 and 71. A requirement-only clause parses and reaches the existing checked generic type limit. The vendor relations exercise applied heads, bodyless requirements, reduction and derivation. The seed relation driver executes both predicates. |

The focused matrix for each booter comprises 98 declaration checks, 98 provider requests and 58 hosted requests. It includes expected rejections. The accompanying seed checks comprise 69 parses, 14 translations and seven linked observations. The scripts run the existing regression drivers separately.

The earlier installation reproduces the identity, nested procedure and dictionary limits with the previous source spelling. The stage keeps the existing action and owner profiles. No new invocation binder, ranking, fallback, formatter or runtime behavior is under test.
