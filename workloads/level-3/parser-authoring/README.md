# Authoring a manifest reader

The [reader](Reader.cod#L98-L116) names the five alternatives in one expression. Each length flows to the corresponding body parser. Mapping the byte count produces a Boolean, which goes straight into the same ordered choice as the three reference rules.

```cod
action counted = noteLength >>= message;
action note = counted <&> isEmpty;
action countedFrame = frameLength >>= payload;
action frame = countedFrame <&> isEmpty;
action rule = note <|> frame <|> reference <|> copy <|> route;
```

The [copy edit](copy.diff) and [reorder](reorder.diff) take the same number of changed lines as in Megaparsec 9.8.3. The extra work is visible in the typed receiver setup, the destination and result projections, and the [whole-arm retry](retry.diff). This is a private implementation for [cod-effects #10](https://github.com/e-wrks/cod-effects/issues/10) under the [implementation handoff](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7852272980). API and production decisions remain open.

## Replay

Use the [private build prerequisites](../private-profile/README.md#build-and-verify) and a GHC package environment containing megaparsec-9.8.3. This run used GHC 9.10.3. Run serially from the checkout root. Nothing is installed.

```bash
set -euo pipefail
level=workloads/level-3
d=$level/private-profile
trial=$(mktemp -d /ws/EvtWorks/cod-stages/parser-authoring.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/build.sh" "$trial"
bash "$d/check.sh" "$trial"
bash "$level/native-bind/verify.sh" "$trial"
bash "$level/parser-authoring/verify.sh" "$trial"
```

The last command assembles a disposable library and checks the actual files. [Reference assembly](reference.sh) selects the original Haskell reader at [16e6c8e](https://github.com/e-wrks/cod-seed/tree/16e6c8ef4ef45ce07109890c087a9f0ba60be8ce/workloads/level-3/transfer-manifest), applies the same [authoring deltas](../transfer-manifest/authoring) and builds each full program. [Verification](verify.sh) walks the CoD patches back to the three-rule reader, reapplies them and compares the copy version byte for byte. Both comparisons use the usual [span and diagnostic projection](../transfer-manifest/authoring/rows.py). It sorts expectations and retains the byte offset, categories, messages and all three spans. It does not compare pretty printing.

The historical [configured, mixed and static controls](../composition) retain their own reader and installed compiler. To run them separately with the sibling effects history available, use the same shell after the preceding commands.

```bash
mkdir -p "$trial/examples/dependent-rules"
git -C ../cod-effects show 386ff77e0897add442b05ab4e27b26ccc5c1a643:papers/examples/dependent-rules/probe.expected \
    > "$trial/examples/dependent-rules/probe.expected"
TMPDIR="$trial" bash "$level/composition/check.sh" "$trial/examples"
```

## What the edits do

Every grammar runs on [changes](../transfer-manifest/authoring/changes.manifest), [trivia](../transfer-manifest/authoring/trivia.manifest), [order](../declarative/order.manifest), [group](group.manifest), [fields](fields.manifest) and [visits](visits.manifest). There are 54 declarations per grammar, including an unterminated final line. The CoD driver builds one plan per file and repeats with fresh 32-bit and 64-bit parser and result regions. All 864 rows matched the Haskell observations across 96 runs. The observer also checks the distinct owner releases.

* On `frame first [4]:ABCD` followed by `copy dispatch from notice`, the five-rule version returns a frame [0,20) with payload [16,20) and an alias [21,46). [Reversing the two frame rules](reverse.diff) commits to the name and expects `=` at 12. Recovery still reads the alias. Wrapping that entire reference arm in `rewind` restores the frame. The regular inline rule only retries through the opening bracket. A bad digit after that bracket commits.
* On `frame dispatch ?` followed by the same copy, left association expects only `=` at 15. [Right association](right.diff) expects both `=` and `[` there. Both recover [17,42). On `ab`, [Edges](Edges.cod) visits the three children once in order. Both groupings finish at 1. The left grouping expects `r` at 1, the right expects `!` at 2, matching [Grouping.hs](../declarative/Grouping.hs). An empty miss on `m` followed by a pure zero stops without entering the third arm. A subsequent miss on `y` preserves both expectations at 0.
* [Limits](limits.diff) adds notes capped at three bytes. `note short 3:界` succeeds. [Reducing the frame limit](small.diff) changes both the argument and its diagnostic. A missing closing bracket immediately after digits preserves the decimal hint. With intervening space only the bracket remains. Horizontal space before the colon is trivia. Space after it is payload.
* The [instrumented reader](visits.diff) turns the pure mapper into a procedure to print visits. The first event follows construction. For `note zero 0:` and `note valid 2:xy` it observes length, body, cleanup, mapper, then true or false respectively. Both stop there. For `4:ABCD` and a missing length only the length reader enters. For `2:x` the body enters and cleans up, and mapping is skipped. Every recovered failure checks the previous published end. The successful fallback cases visit three, four and five rules respectively.
* In Edges the producer consumes `a`, prepares zero, then its finally clause throws. The trace ends with 50, 51, 52, 41, 1 for entry, cleanup, the checked handler, the original pending value and cursor. Neither continuation nor fallback enters. The [nested run](nested.inc) reuses the outer plan at a nonzero cursor with a second source, fresh scratch and a separate result tree. It returns through reordered owner labels, closes scratch and observes the live root and source after writes of 77 and 90. The saved end stays 20. The outer cursor and remaining rows agree with a run without reentry.

## Boundaries and costs

The private [boundary](pcl/Boundary.cod) owns session installation, straight-line commitment, attempt, labels, guarded child entry, delimiters and recovery. Each child starts fresh. The existing ordered-choice and continuation operations retain their own checkpoints, consumption and hints. The closing delimiter succeeds before the [node](Tree.cod) is updated. The application keeps a scratch draft and one reusable result node per run. It streams observations of accepted declarations. Keeping every node for later inspection would need a different allocation policy.

The [guarded provider](../private-profile/guarded/pcl/Alternative.cod) is reused with the [argument relation](passage.diff) on the method, selected implementation and stored continuation. [Monad](monad/__modu__.cod) re-exports the operations and implements the mapping spelling with the selected bind. The actual mapper is a receiver-bound pure function. Its private parameter accepts an action, so this does not enforce the narrower general mapping contract. Changing just that parameter to `func(A) -> B` fails at both mapped expressions. Parsing still uses the private nominal marker, with inferred needs and synchronous rejection. The declared cap head against that marker fails at Alternative 19:8. A nonempty exported parser cap with the rejection need reaches an unsupported generic type at the stored continuation. Neither path is counted as implementing general parser caps. See v0.5.0 [Monad, Proposed capabilities for composition](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/libraries/Monad.md#proposed-capabilities-for-composition) and [Calls, Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#passability-at-an-action-parameter).

The driver calls the real [view-taking plan](Reader.cod#L60-L97) with fresh S, P and N. It receives `Parsed[S,N]` with a live readonly source and node, saved end, kind and emptiness. Inside the plan, niladic operations use the installed session and draft. Two scalar delivery slots support guarded bind. The mixed view crosses the plan call. It does not traverse a generic choice payload. The nested test explicitly forwards the three scalar fields and re-exposes the caller's two targets after the handler returns. The reader needs eight typed leaf bindings, a plan holding the final action, one mixed-owner call method and one rejection handler at the per-line call. All five alternatives share these adapters. Raw inferred `action noteLength = make Note in g {}` stopped at the binding. Passing the mixed action through every driver formal hit the generic-call limit at the first multi-argument step. Selecting it on the prepared plan works. See [Calls, Owners bound at action invocation](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#owners-bound-at-action-invocation).

[Counts](costs.py) include imports, comments and every nonblank line. Each edit is relative to the indicated preceding version.

| Complete edit | CoD reader | Haskell reference |
| --- | ---: | ---: |
| Three rules | 202 | 301 |
| Add bounded notes | 212 (+13/−3) | 313 (+21/−9) |
| Add copy | 219 (+8/−1) | 320 (+8/−1) |
| Reorder, reverse or right-group from copy | 219 (+1/−1) | 320 (+1/−1) |
| Retry from reverse | 222 (+6/−3) | 320 (+1/−1) |
| Smaller maximum from copy | 219 (+2/−2) | 320 (+1/−1) |

The copy reader uses 16 lines for imports and naming, 39 for leaves, 37 for result transport, 19 for assembly, 47 for observation, 44 for the runner and 17 for opening input. Add two lines for Node. Private support adds 114 boundary, 54 provider, 14 requirement and seven mapping/re-export lines, giving 410 total. The 320-line Haskell file includes 202 lines of reporting, drivers and additional controls. Neither total includes the underlying parsing library, compiler, native file services, test generator or the independent fault and reentry probes. The earlier installed copy readers separately measured 191 configured, 195 mixed and 191 static application lines before shared support and observation.

The linked copy object measured 916,824 bytes. Preparing the graph in the default 32-bit owner took 17 requests for 287 bytes, versus 15 for 254 without copy. Earlier configured, mixed and static preparations took 13 requests for 166, 187 and 194 bytes. On the 21 changes the new result node took one 48-byte request per run. Parser scratch took 198 requests for 4,224 or 5,624 bytes respectively. These are requested bytes from the [storage observer](../declarative/observe_storage.c), excluding the source and C runtime.

## Compiler verification

The [private compiler patch](../private-profile/compiler.patch) changes four CoD files by +58/−1 against b8d3dc3. Executable driver object `.text` grew from 132,032,415 to 132,088,799 bytes. No native primitive changed.

1. A procedure such as `keyword(word)` with an incoming requirement previously linked but stopped in declarations at 45. The declaration summary carried builtin void without typed input rows. ModuleGraph marks the affected families from the existing effect result. The ordinary typed publisher now supplies the checked parameters and operand result for supported fixed procedures before any summary. Passing the two typed spans into the draft constructor avoids a further owner-proof stop on an indirect subfield of the installed view.
2. A saved scalar in a guarded continuation now checks the selected formal's mode, producer identity and direction of passage. The unchanged compiler stopped at the first marked bind. Borrowed and writable modes remain outside this scalar delegation. The separate [native bind](../native-bind) suite preserves the five inputs at 2396a80, including ordinary loans and views.
3. The reader uses declaration checking, C provider generation, object emission and actual linking with the checkout's file providers. A bare hosted file reader lacks those provider implementations. Edges uses hosted execution. [Eight negatives](negative.py) run through declarations, provider generation and hosting, with no rejected output. Missing context and missing rejection supply are independent. The wrong bind retains the later return mismatch in both checking modes. Crossed owners and a scratch root fail at their uses. Incomplete diagnostic coverage remains explicit where reported.
