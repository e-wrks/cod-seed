# Commit after recognition

A shared prefix can still lead to different productions. In the [manifest reader](../Reader.cod#L25-L51), wait for `[` or `=` before calling `cut()`. The call returns. For example, the length can cross `>>=` and the body can then reject a short payload. The reader reports the selected frame error instead of trying an unrelated arm.

See [the decision](https://github.com/e-wrks/cod-effects/issues/10#issuecomment-7871461108), [Parser § Committing to a production](https://github.com/e-wrks/cod-lang/blob/7011266e3cbc9674b0356df64ab3536370b86a63/spec/libraries/Parser.md#committing-to-a-production) for the next library revision, and CoD v0.5.1 [Calls § Installing a declared symbol](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/Calls.md#installing-a-declared-symbol). This is a private implementation.

## Replay

From the repository root use a fresh [private driver](../../private-profile#build-and-verify) in `$driver`. This historical regression uses its own matched library. The [short review](../../../README.md#writing-a-grammar-with-pcl) now uses the regular compiler.

```bash
bash workloads/level-3/parser-authoring/cut/check.sh "$driver"
```

For another caller use an empty directory with `bash workloads/level-3/parser-authoring/stage.sh "$driver" "$dir"`, then `"$dir/bin/cod-booter" --run "$caller"`. Use a 65536 KiB stack. Import `cut` from `pcl/Boundary.cod`. The driver supplies the current context through `during`. Neither the grammar nor the author of a bind supplies a cut implementation. The checked driver still needs an outer `@reject` installation in [Frames](Frames.cod). Its sentinel must never run.

## Why placement matters

[Frames](Frames.cod) gives the real bound reader a deliberately permissive last alternative. The source has four lines, with no final newline.

```text
frame a [x]:x
frame a = old
frame a [1]:q
frame a [1]:x
```

| Placement | Result by line | Published / registered |
| --- | --- | --- |
| No cut | raw, alias, raw, frame | 4 / 0 |
| After the shared prefix | failure at 9, 22, 40, then frame | 1 / 3 |
| After each delimiter | failure at 9, alias, failure at 40, frame | 2 / 2 |

Both operand orders and both associations give `41 9 2 41 40 1 2 2` with the delimiters. Cleanup prints the still-pending 41 on a failed assignment. The third line expects only x, even though the producer already delivered 1. A separate earlier arm fails at byte 10 but the chosen first-line error remains at 9. Another case rejects a bad reference at 23. A later choice can accept z after x misses. When both later children miss, the outer choice still skips raw. A successful zero stays successful, as does a false empty-test result in the full reader. Throwing in producer cleanup after a cut reaches the checked handler with 41 intact.

[Nested](Nested.cod) runs on `[x]?`. The inner item cuts at 1, rejects, hides tentative vocabulary and publication, registers a diagnosis and repairs to 3. The outer rule then expects !. Without an outer cut its sibling starts at 0 and ends at 4 with zero registered errors. With a prior outer cut it stops at 3 with one. The script removes one protection at a time. Leaking the inner mark gives 3/1 twice. Losing the inner rejection destination skips repair and gives 1/0 in the committed case.

[Free](Free.cod) calls the free choices directly inside the same context. A low-level miss immediately after a cut cannot retry even at the entry byte. A later uncommitted choice advances to 1. A second cut in the middle of three arms rules out the third. The count reaches 2 and returns to 0 outside the parse.

## Shared storage and limits

The [shared checkpoint](https://github.com/e-wrks/cod-seed/blob/e8b6ea5e9aed3bbfbc7e7255019373c09736593d/workloads/level-3/parser-backtracking/pcl.diff) snapshots one UInt64 on ParseSession. On rejection, restore the visible prefix and publication count. If this arm saw a cut, propagate its failure and recovery position, bypassing retry and any merge with an abandoned sibling. Otherwise perform normal backtracking. The incremental Boolean fold uses the same retry decision. Low-level clients without cuts still work without `@active`.

Both `during` and `with_recovery` save the enclosing count and restore it on exit. The inner item can start from that number because choices compare against their own entry. [Boundary](../pcl/Boundary.cod) supplies the local rejection destination with `item`. The count belongs to the active session, so free children must use that same session. This does not undo arbitrary writes or specify counter exhaustion or a new policy for optional or explicit lookahead.

The [earlier view](https://github.com/e-wrks/cod-seed/blob/7ad90581fb7e42ccbbf6f868ba0e68b55f0d3a12/workloads/level-3/parser-authoring/pcl/Boundary.cod#L141-L142) ran the literal `@active.cuts <-:+ 1` with `default UInt64`. A free choice could not see that view-local count and entered the fallback. With the session field, `@active.run.cuts <-:+ 1` stops at the selected transfer (142:5). Even the smaller direct reference symbol below stops at product storage (5:22).

```cod
default UInt64;
using symbol "std:io" @print
data Counter { cuts:UInt64 }
ref symbol @active:Counter in P ∀[owner P];
proc cut() -> void { @active.cuts <-:+ 1; }
```

## Inferring the update

The [working procedure](../pcl/Boundary.cod#L141-L144) uses one session field for both choice APIs.

```cod
export proc cut() -> void {
    var cuts -> @active.run.cuts
    cuts <-:+ 1
}
```

The [declared place alias](https://github.com/e-wrks/cod-lang/blob/v0.5.1/design/CallableViewsAndCaptures.md#declared-place-aliases) takes its kind, owner and access from the selected slot. The path crosses a reference to the session and ends at a UInt64 value field. The alias selects that place once. [Places](Places.cod) prints `42 73 73 75 7`. Another write reaches the alias, and after replacing the receiver the saved place still updates the original counter to 75. The fresh counter remains 7.

For [augmented transfer](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/Source.md#symbolic-tokens-and-operations), the private checker uses [numeric context before defaulting](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/Source.md#numeric-inference-and-text-literals). Built-in UInt64 addition supplies the context for 1. With a visible arithmetic family the ordinary selector first considers the literal by value. [Controls](inference.py) cover both default orders, grouped and signed literals, bounds, explicit operand types, incompatible ownership and readonly writes. The block reader recognizes the next augmented assignment even on the same line.

[Arithmetic](Arithmetic.cod) isolates the remaining execution limit. Ordinary `n + 1` selects the visible method and returns 97. The previous augmented path silently produced 42 with `1:UInt64`. The private driver now stops at 5:5 for either spelling of the operand when a method wins. Its load, arithmetic and store sequence can emit only the built-in operation. A competing UInt64/UInt8 signature leaves bare 1 ambiguous. A UInt8/UInt8 method is inapplicable to the left operand and the built-in update gives 42. The same checks run with a local and an imported method. Selecting only an unrelated export leaves the alias update intact. Selecting the operator with either `using` or `import` blocks that update. Failed checks leave no provider.

The [original helper](https://github.com/e-wrks/cod-seed/blob/c31893e0bbd4a09395e4abc2aa27273247805a9d/workloads/level-3/parser-authoring/pcl/Boundary.cod#L141-L146) needed three independent accommodations. Removing only `val` failed at 144:9, removing the default failed at 144:5 and removing the alias terminator failed at 145:5. The replay now gets `1 2 0` with no annotations and with each of `val var`, `default UInt64` and `1:UInt64` independently restored. This covers the existing value-place subset. A reference slot is outside that subset. Writing `ref var` stops in reading at 142:9 (code 19), before kind checking. The independent binding `ref cuts = @active.run.cuts` remains a separate [reference binding](https://github.com/e-wrks/cod-lang/blob/v0.5.1/spec/Storage.md#payload-transfer-and-place-selection).

Against c31893e, the assembled private compiler changes four CoD files (+43/−10 lines). Its driver object gains 30,720 bytes of `.text` on the pinned SDK. The reduced counter through the first three observations uses 4,323 bytes of `.text` with either spelling. The helper loses two nonblank lines including a comment. The grammar still allocates 301 bytes in 17 requests and the 21 changes still use 259 scratch requests. The focused replay runs 213 commands covering declaration checks, provider generation and hosting.

## [Cut delivery](https://github.com/e-wrks/cod-seed/tree/b8a5210daa8a34477bc8831aab01ba1e1422fc1f/workloads/level-3/parser-authoring) cost against [611017b](https://github.com/e-wrks/cod-seed/tree/611017b8039414bce710cdf2067e5f3431ddc667/workloads/level-3/parser-authoring)

* The grammar adds one imported name and two statements. The boundary grows from 117 to 127 nonblank lines. The staged Choice source changes by +30/−16 lines. Session and Run add one line each. Eleven hand-built sessions initialize the same field. The capacity-refusal control adds eight bytes to each limit to keep refusing the next diagnostic.
* On the 21 changes, scratch requests drop from 343 to 259 as the reader skips abandoned siblings. Requested bytes fall from 7,306 to 5,574 at 32 bits and from 9,866 to 7,462 at 64 bits. The grammar retains 17 requests for 301 bytes. Each result still uses one 48-byte node.
* Reader object `.text` grows by 5,424 bytes at either grammar width. The place alias adds 128 bytes of that over the separate reference binding with identical storage counts. The nine-line operator control never cuts. It retains 157 requests and uses eight more scratch bytes. See the [other regressions](../../parser-backtracking#readers-related-clients-and-costs).
