# Knowhow source reader

Run `cod-booter --run workloads/level-2/knowhow/__main__.cod` from the checkout. The driver calls the booter's source reader with two independent examples at each owner width.

- `41` twice checks two adjacent bodyless requirements on a single line, a separate ordinary promise and an applied constraint in a function's `where`. The identifier `knowhow_more` remains usable.
- `42` twice checks a conditional implementation with a nominal upper bound and a concrete function body. The body is a syntax sample only.

The same block syntax serves a new head and a fulfillment. Distinguishing them requires [module selection](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Modules.md#selecting-knowhow-implementations). This driver inspects the syntax supplied to [constraint checking](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Calls.md#knowhow-constraints-and-free-operations). It does not select or invoke an implementation.
