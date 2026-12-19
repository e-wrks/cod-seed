# Keep the positions of missing arguments

The [two-line input](calls.input) begins with `f(a,,g(x,y),,z)`. The [strict reader](../Reader.cod#L118-L165) rejects the call at byte 4. The [grammar edit](reader.diff) keeps a tree alongside the errors.

```text
invalid | f(a, missing@4, g(x, y), missing@12, z) | expected term at 4 | expected term at 12
tree ok()
```

**The grammar chooses the node.** Add `Missing { at:UInt64 }` to Expr, import `missing_argument` and handle that event in the expression builder immediately before `build_terms`.

```cod
if (missing_argument(step)) { missing_node(output, step.first) }
```

The constructor follows the same result-owner convention as [name_node](../Reader.cod#L35-L39).

```cod
proc missing_node(ref draft:ResultSlot[Expr] in N, offset:UInt64) -> void ∀[owner N] {
    const ref hole = make Missing in N { at <- offset };
    (draft.node = hole):void
}
```

Leave the slot empty for strict parsing. The library calls the builder once more on an eligible miss. A builder with side effects should discriminate events. The hook covers the iterative named-call path in [Expressions](pcl.diff). It leaves the standalone list parser and other productions alone.

**Trailing permission stays independent.** The last argument of `open_call(step, name.past, false)` controls a trailing comma. With either setting, `f()` is empty. Leading and middle omissions need the missing-node handler.

| Input | Strict | Trailing only | Missing only | Both |
| --- | --- | --- | --- | --- |
| `f(a,)` | Error | a | a, missing | a |
| `f(,)` | Error | Error | missing, missing | missing |
| `f(a,,b)` | Error | Error | a, missing, b | a, missing, b |

## Completion, progress and lifetime

The loop offers a gap only when an ordinary term expectation fails without consumption at the start of an argument. It checks for a comma or a required closing parenthesis. An allowed close takes precedence. A supplied node permits the list to consume exactly one delimiter, register the original diagnostic and append through the existing argument draft. The progress check still runs. [A nonadvancing success](no-progress.inc) fails at byte 2 with `argument expression must advance within input`. A missing operand after an infix operator, a stray token and an unclosed call still take the ordinary error path. See [edge cases](edges.input) and [results](edges.expected).

A complete row with diagnostics gets the grammar's `Recovered` tag. A skipped line has no new publication. The [diagnostic bundle](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/libraries/Parser.md) stays nonempty for a recovered tree, so the parse remains invalid. The file driver visits the bundle in scratch. It then closes scratch and walks the entire tree in the result owner. The [renderer](../render.py) checks each missing node against its separately reported byte and term label. It also checks that the native row tag agrees.

[Retry](retry.inc) first publishes a definition and a damaged call. A speculative third row adds two diagnostics and then fails an EOF check. The sibling sees the original cursor, two publications, one visible definition and the earlier diagnostic. It rereads the row. The [final observations](retry.expected) contain each of the three errors once and a later binary expression using the first definition. This uses the existing [choice checkpoint](https://github.com/e-wrks/cod-lang/blob/6d8db6a19beb1d1f183aac5bfef604e21ac9fb76/spec/libraries/Parser.md#backtracking-at-choice). The losing draft remains allocated until its owner closes.

## Replay and cost

Use [the private driver](../../private-profile#build-and-verify) in `$driver` from the repository root. [Staging](../../parser-authoring/stage.sh) applies the library edit to a fresh copy. The original compiler, strict source and installed library stay unchanged.

```bash
bash workloads/pcl.sh "$driver"
bash workloads/level-3/operator-declarations/missing/check.sh "$driver"
bash workloads/level-3/parser-authoring/cut/check.sh "$driver"
```

[The focused check](check.sh) compares the unchanged strict grammar before and after the library edit, including the [eleven earlier rows](comparison.input). It checks declarations, providers and linked execution. The [user decision](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7872928926) concerns this private reader. The [original comparison](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7872754858) remains independent.

* The grammar adds six net nonblank lines for the import, node and opt-in, four for recovery status and two for trace output. The reader goes from 413 to 425 (+17/−5). The private library changes by +42/−6, including its re-export. The Python trace decoder adds 12 net lines.
* On the pinned SDK, reader object `.text` was 863,696 bytes before the library edit, 879,504 with the new library and strict caller, and 883,360 with recovery enabled.
* For the two-line input the strict reader requests 1,507 bytes in 41 scratch reservations and 497 in 19 result reservations. The tolerant reader requests 1,874 in 55 and 857 in 36. It keeps the whole call. Replacing both gaps with b gives the same counts on both paths, 1,772 in 51 and 859 in 36. These are requested bytes. The observer checks scratch release before result release.

### Movement and separate open failure

On Linux the [movement observer](../../fixity-expressions/observe_move.c) forces each backing growth to move. The 17-line edges trace was byte-identical with and without the observer. Both strict builds moved three times. The edited reader moved four times, with scratch growing to 16,384 bytes and the result region to 8,192. The early holes and following expressions survived through reporting.

**The old reader can also fault on growth.** For the separate compiler review, append `--stress` to the focused check. This deliberately exercises a known segmentation fault with core dumps disabled. The script reports each process status independently. `Before` uses [24b4b41](https://github.com/e-wrks/cod-seed/tree/24b4b4136b7a91254bf387b915644ece6f5d7a41/workloads/level-3/operator-declarations) sources, `Strict` changes only the library and `Edited` also applies the grammar edit. Each receives the same LF-terminated lines of `x + y` without an operator declaration or call. On this host all three moved once and wrote 303 and 333 trace words at 10 and 11 lines respectively. At 12 all three moved once and exited 139 before writing a trace. A separate long file of 250 valid `f(a,b,g(x,y),c,z)` lines also faulted here on the original and edited readers without forcing movement. The exact cause remains open. The focused results establish survival on the exercised inputs only.
