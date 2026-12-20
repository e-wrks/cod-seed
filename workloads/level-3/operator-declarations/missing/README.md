# Keep the positions of missing arguments

The [two-line input](calls.input) begins with `f(a,,g(x,y),,z)`. The [strict reader](../Reader.cod#L96-L137) rejects the call at byte 4. The [grammar edit](reader.diff) keeps a tree alongside the errors.

```text
invalid | f(a, missing@4, g(x, y), missing@12, z) | expected term at 4 | expected term at 12
tree ok()
```

**The grammar chooses the node.** Add `Missing { at:UInt64 }` to Expr, import `missing_argument` and handle that event in the expression builder immediately before `build_terms`.

```cod
if (missing_argument(step)) { missing_node(output, step.first) }
```

The constructor follows the same result-owner convention as [the name branch](../Reader.cod#L96-L105).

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

The loop offers a gap only when an ordinary term expectation fails without consumption at the start of an argument. It checks for a comma or a required closing parenthesis. An allowed close takes precedence. A supplied node permits the list to consume exactly one delimiter, register the original diagnostic and append to the current call’s list. The progress check still runs. [A nonadvancing success](no-progress.inc) fails at byte 2 with `argument expression must advance within input`. A missing operand after an infix operator, a stray token and an unclosed call still take the ordinary error path. See [edge cases](edges.input) and [results](edges.expected).

A [new row](../Reader.cod#L76-L82) starts in `Syntax`. Only a [complete expression](../Reader.cod#L190-L204) installs a tree. The edit checks how many diagnostics that expression added to choose `Parsed` or `Recovered`. An earlier error cannot mark a later clean tree invalid. The publication count is independent. The runner also delays the count until after append. Removing the close from the two-gap input leaves an error at byte 14 and no tree for that line in both versions. The [diagnostic bundle](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/libraries/Parser.md) stays nonempty for a recovered tree, so the parse remains invalid. The file driver visits the bundle in scratch. It then closes scratch and walks the entire tree in the result owner. The [renderer](../render.py) checks each missing node against its separately reported byte and term label. It also checks that the native row tag agrees.

[Retry](retry.inc) first publishes a definition and a damaged call. A speculative third row adds two diagnostics and then fails an EOF check. The sibling sees the original cursor, two publications, one visible definition and the earlier diagnostic. It rereads the row. The [final observations](retry.expected) contain each of the three errors once and a later binary expression using the first definition. This uses the existing [choice checkpoint](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/libraries/Parser.md#backtracking-at-choice). The losing draft remains allocated until its owner closes.

## Replay and cost

The [runner](check.sh) takes a regular build directory and optionally the checked successor. It applies only the grammar edit. Both versions use the same bundled library.

```sh
bash workloads/level-3/operator-declarations/missing/check.sh build
bash workloads/level-3/operator-declarations/missing/check.sh build build/checked/bin/cod-booter
```

The edit adds 12 and removes three nonblank lines including reporting. The complete readers take 389 and 398 nonblank lines, down from 412 and 424 at [34726db](https://github.com/e-wrks/cod-seed/tree/34726db/workloads/level-3/operator-declarations). Each eligible miss enters the builder once to request a node. A supplied node then uses the ordinary argument append path. The delimiter must advance the input before another item is attempted. The [strict](../Reader.cod) and [tolerant](reader.diff) readers both check the ordinary progress rule.

On the regular seed-built booter, strict and tolerant object `.text` measured 966,144 and 969,488 bytes, previously 969,344 and 973,296. The observer records requested bytes and reservation counts separately from backing capacity.

| Input | Result owner, 32-bit | Previous result owner | Scratch, 64-bit, unchanged |
| --- | ---: | ---: | ---: |
| [Damaged](calls.input), strict | 493 in 18 | 497 in 19 | 1,507 in 41 |
| Damaged, tolerant | 845 in 33 | 857 in 36 | 1,874 in 55 |
| Replace each gap with `b`, either reader | 847 in 33 | 859 in 36 | 1,772 in 51 |
| 600 nested-call lines then `ok()`, either reader | 342,277 in 13,810 | 347,081 in 15,011 | 609,757 in 19,219 |

Each completed call keeps the tail slot as well as the head. This saves a separate header reservation. A failed call's tentative list remains in the result owner until close. The runner checks that the four siblings of `f(g(a),h(b,c),z(),i(d))` retain their own arguments after scratch closes.

The [growth checks](../../reader-growth/rows.py) compare every row and offset after scratch closes, in both ordinary and forced-move runs, including all 601 rows of the largest case. The [pre-migration evidence](https://github.com/e-wrks/cod-seed/tree/e8b6ea5e9aed3bbfbc7e7255019373c09736593d/workloads/level-3/operator-declarations/missing) retains the old failure and private control separately.
