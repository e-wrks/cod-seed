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

Leave the slot empty for strict parsing. The library calls the builder once more on an eligible miss. A builder with side effects should discriminate events. The hook covers the iterative named-call path in [Expressions](../../../../booter/library/pcl/Expressions.cod). It leaves the standalone list parser and other productions alone.

**Trailing permission stays independent.** The last argument of `open_call(step, name.past, false)` controls a trailing comma. With either setting, `f()` is empty. Leading and middle omissions need the missing-node handler.

| Input | Strict | Trailing only | Missing only | Both |
| --- | --- | --- | --- | --- |
| `f(a,)` | Error | a | a, missing | a |
| `f(,)` | Error | Error | missing, missing | missing |
| `f(a,,b)` | Error | Error | a, missing, b | a, missing, b |

## Completion, progress and lifetime

The loop offers a gap only when an ordinary term expectation fails without consumption at the start of an argument. It checks for a comma or a required closing parenthesis. An allowed close takes precedence. A supplied node permits the list to consume exactly one delimiter, register the original diagnostic and append through the existing argument draft. The progress check still runs. [A nonadvancing success](no-progress.inc) fails at byte 2 with `argument expression must advance within input`. A missing operand after an infix operator, a stray token and an unclosed call still take the ordinary error path. See [edge cases](edges.input) and [results](edges.expected).

A complete row with diagnostics gets the grammar's `Recovered` tag. A skipped line has no new publication. The [diagnostic bundle](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/libraries/Parser.md) stays nonempty for a recovered tree, so the parse remains invalid. The file driver visits the bundle in scratch. It then closes scratch and walks the entire tree in the result owner. The [renderer](../render.py) checks each missing node against its separately reported byte and term label. It also checks that the native row tag agrees.

[Retry](retry.inc) first publishes a definition and a damaged call. A speculative third row adds two diagnostics and then fails an EOF check. The sibling sees the original cursor, two publications, one visible definition and the earlier diagnostic. It rereads the row. The [final observations](retry.expected) contain each of the three errors once and a later binary expression using the first definition. This uses the existing [choice checkpoint](https://github.com/e-wrks/cod-lang/blob/6d8db6a19beb1d1f183aac5bfef604e21ac9fb76/spec/libraries/Parser.md#backtracking-at-choice). The losing draft remains allocated until its owner closes.

## Replay and cost

The [runner](check.sh) takes a regular build directory and optionally the checked successor. It applies only the grammar edit. Both versions use the same bundled library.

```sh
bash workloads/level-3/operator-declarations/missing/check.sh build
bash workloads/level-3/operator-declarations/missing/check.sh build build/checked/bin/cod-booter
```

The grammar changes by 17 added and five removed nonblank lines including reporting. Each eligible miss enters the builder once to request a node. A supplied node then uses the ordinary argument append path. The delimiter must advance the input before another item is attempted. The [strict](../Reader.cod) and [tolerant](reader.diff) readers both check the ordinary progress rule.

With the [regular seed-built driver](https://github.com/e-wrks/cod-seed/tree/2baeec4) the strict and tolerant reader objects used 963,504 and 967,456 bytes of executable text. For the two-line [damaged input](calls.input) the strict reader requested 1,507 bytes in 41 scratch reservations and 497 bytes in 19 result reservations. The tolerant reader requested 1,874 bytes in 55 and 857 bytes in 36. On the valid replacement both readers requested 1,772 bytes in 51 and 859 bytes in 36. The observer saw three and four backing moves respectively on the edge cases.

The [growth checks](../../reader-growth/rows.py) compare every row and offset after scratch closes, in both ordinary and forced-move runs, including all 601 rows of the largest case. The [pre-migration evidence](https://github.com/e-wrks/cod-seed/tree/e8b6ea5e9aed3bbfbc7e7255019373c09736593d/workloads/level-3/operator-declarations/missing) retains the old failure and private control separately.
