# Knowhow declarations

## Syntax

Run `cod-booter --run workloads/level-2/knowhow/__main__.cod` from the checkout. The driver calls the booter's source reader with two independent examples at each owner width.

- `41` twice checks two adjacent bodyless requirements on a single line, a separate ordinary promise and an applied constraint in a function's `where`. The identifier `knowhow_more` remains usable.
- `42` twice checks a conditional implementation with a nominal upper bound and a concrete function body. The body is a syntax sample only.

The same block syntax serves a new head and a fulfillment. Distinguishing them requires [module selection](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations). This driver inspects the syntax supplied to [constraint checking](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations). It does not select or invoke an implementation.

## Vocabulary and free families

Use `--check-declarations` and `--run` on `Client.cod` and `ByValue.cod` with each of `--ptr-bits 32` and `--ptr-bits 64`.

- `Vocabulary.cod` declares the [ordering vocabulary](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md). `Renamed.cod` imports and re-exports both heads and the directional operation under new names.
- `Bounds.cod` shares one type parameter across two operations. Each signature declares its own owner S. Both use a renamed result type imported after the block.
- `Client.cod` selects these exports and prints `41` for the signed Ordering check. It needs no implementation or executable entry for the requirements.
- `ByValue.cod` checks a standalone vocabulary with only a value parameter and result. This exercises declaration storage without the extra space used for reference arguments.

Both modes should reject each of these files at binding.

| Source | Rejection |
| --- | --- |
| DuplicateBinder, DuplicateOp | Repeated head parameter or required family |
| MissingType, LooseOwner | Unbound type or an owner introduced only by another signature |
| NotType | A knowhow head in the result type position |
| Collision, Reverse | An ordinary definition and required family claim the same name, in either order |
| MissingBare | Selecting only the head does not introduce its operation as a bare name |

## Concrete implementations

A shipping module compares a parcel's weight with a warehouse limit. The two record types come from `Dimensions.cod`. The operation required by `CrossComparable[Parcel,Limit]` accepts independently owned inputs and returns the vocabulary's nominal `Ordering`. The [knowhow contract](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations) permits either a function or a procedure under this procedure ceiling.

Check these modules with `--check-declarations` and `--run` at both widths. Successful checks produce no output. No comparison should run at module startup.

- `CheckExports.cod` selects the fulfilled families from `ParcelOrder.cod` and `Both.cod`. The latter supplies the bounds operations in reverse order.
- `Aliased.cod` selects the head after the implementation, renames it and the result enum, and reverses the declaration order of two independent owner roles.
- `LocalEffect.cod` supplies a scalar symbol before calling a helper that requires it. `Ambient.cod` must fail because that incoming requirement survives without the installation.

Other rejections isolate each contract check.

| Source | Rejection |
| --- | --- |
| UsingOnly | The head was selected without extension permission |
| Repeat, Missing | One bound supplied twice or the other omitted |
| WrongKind | A procedure supplied for a function requirement |
| SameOwner | An implementation demands a shared owner |
| WrongEnum | A second nominal enum with the same cases and backing |
| BadFunc | The function body calls a procedure |

These checks cover declaration, body checking and export. Selecting an implementation for an invocation is a separate check.
