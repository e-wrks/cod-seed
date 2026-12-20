# Borrowing a tree from either owner

[Results and cleanup, bounded existential owners](https://github.com/e-wrks/cod-lang/blob/e1ba204acdbee379a70ac4a0ebe01b3fc57cf065/spec/ResultsAndCleanup.md#bounded-existential-owners)
assigns the choice of N to the producer. [Select.cod](Select.cod),
[Compare.inc](Compare.inc) and [Prefer.inc](Prefer.inc) preserve the ordinary
examples in [Parameter unification](https://github.com/e-wrks/cod-lang/blob/e1ba204acdbee379a70ac4a0ebe01b3fc57cf065/design/ParameterUnification.md#when-the-result-chooses-its-owner).
A call can name X and Y in a call clause. It cannot supply N.

Run from the repository root after the [regular bootstrap](../../../README.md).

```sh
ulimit -s 65536
python3 -B workloads/level-2/borrowed-result-owners/check.py build/bin/cod-booter
python3 -B workloads/level-2/borrowed-result-owners/check.py build/checked/bin/cod-booter
```

* [Run.inc](Run.inc) starts with three equal atoms. Two trees share an owner.
  The first targets in different regions can have equal offsets. Both runs
  print 43, 47, 53, 43, 43, 53 after edits. A separately linked executable
  forces both regions to move, at both regional pointer widths.
* [MoveCleanup.inc](MoveCleanup.inc) forwards the original selection. During
  cleanup a writable marker moves the same region and increments the selected
  atom. The independently opened loan must still identify the original tree
  and read 42 or 54. The linked control observes four more moves.
* [Choices.inc](Choices.inc) distinguishes owner identity, target identity,
  selection of the cached target, guarded equality of atoms and the
  long-lived result. Four actual trees and two flags give 64 cases.
* [Custody.inc](Custody.inc) proves the selection before consumption.
  Testing after consumption is too late. [Cleanup.inc](Cleanup.inc) replaces
  a pending selection and separately cancels delivery. Expect 47 and 73.
* The checker runs declaration, C provider and hosted commands. Rejections
  must leave fresh provider directories empty. The tests distinguish a
  missing proof from an inequality proved by the enclosing branch.

This exercises local ordinary procedures with a single borrowed readonly
record result, one explicit binder and up to two distinct owner roles.
The checked implementation transports the locator and the actual controller
through the ordinary result area. Opening the owner confers no allocator.
The C++ seed translates the booter. The two CoD compilers check these sources.
