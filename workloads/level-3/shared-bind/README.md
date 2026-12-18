# Does a rejected choice reach the continuation?

On `r`, both letter readers miss. Only the fallback consumes the byte. Replace the second letter reader with an empty success returning **false**. Now `read_r` consumes the byte and `as_bit` receives zero at offset 1. The fallback stays idle. [Reader.cod](Reader.cod) builds this grammar once and invokes it in fresh sessions.

```cod
action flag = want_a <|> want_b;
action changed = twice(flag,read_r,as_bit);
action result = changed <|> fallback;
```

This private [#77 comparison](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7826894559) starts at [cc0b756](../choice-exits/README.md). Its targets are draft #72 at a075478, [one helper](https://github.com/e-wrks/cod-lang/blob/a07547838aea69e93421be6d98c6e5789fa220cc/design/ActionReceiverConstraints.md#can-a-choice-feed-both-binds) and [choice and sequencing](https://github.com/e-wrks/cod-lang/blob/a07547838aea69e93421be6d98c6e5789fa220cc/spec/libraries/Monad.md#choice-and-sequencing-in-the-trial). The experiment uses the earlier nominal markers, scalar action profile and [#82 introducers](https://github.com/e-wrks/cod-lang/blob/5fde2e3d727fc4ca69844b30dc2b1ef594bea69a/spec/Source.md#generic-clause-introducers). It establishes no general cap support or public change.

## Replay

From the primary Linux x86-64 checkout with the pinned SDK and 1259b0c runtime and provider objects, reserve the private build lane and run

```sh
set -eu
h=workloads/level-3/shared-bind
work=$(mktemp -d /ws/EvtWorks/cod-stages/shared-bind.XXXXXXXX)
bash "$h/prepare.sh" "$work"
python3 -B "$h/verify.py" "$work"
python3 -B "$h/regression.py" "$work"
```

[prepare.sh](prepare.sh) stages the previous private compiler and applies [compiler.patch](compiler.patch) only to the second copy. The same private seed builds both booters and checks generated provider files against the primary build. No successor build or installation. [clients.sh](clients.sh) gives each compiler a separate copy of the proposed monad vocabulary and pcl modules. The original private bundled libraries remain available for the earlier bind and choice controls. The staged copies use `∀` in declarations and infer the historical packet actions' incoming requirements. Original sources and patches stay pinned.

[verify.py](verify.py) runs declaration checking, provider generation and hosting. [clients.py](clients.py) assembles the caller and library edits. [regression.py](regression.py) reuses the cc0b756 verifier with the new compiler and the previous private library. Use `JOBS=1` for serial clients. The default is four workers. Inspect `$work/test/clients`, the adjacent profile directories and the command logs before retiring scratch.

The shared-bind suite checks 59 clients in three modes. Expect 35 successful clients, 22 located rejections and two deliberately misordered or incomplete drivers that compile and trap at the specified missing case. The 117 previous choice commands retain 24 successes, 14 rejections and one split case per suite. The earlier direct cleanup capture still executes while the standalone commands reject it. The earlier 250-trace matrix still agrees.

## What the compiler executes

The [nine-line imported helper](../native-action-bind/native/Twice.cod) requires only [Monad](../native-action-bind/native/Monad.cod). Its body is `return x >>= k >>= h`. No session, parser name, choice evidence or explicit type application enters the helper. Both uses consume the same selected implementation. The method parameters specialize first to bool → UInt64, then UInt64 → bool. The second source action carries the first call's checked departures. The caller separately selects Alternative.

* **Both** runs the parser and [ordinary control](../action-syntax-and-pcl/reader/TraceUse.cod) in one native program through the one helper. The parser uses [Bound in pcl](Bind.inc). [Ordinary](../generic-action-architecture/native/Ordinary.cod) uses nested invocation. Renaming the ordinary selection preserves both. Removing that selection leaves the parser call valid and rejects the ordinary call. Adding a 77 marker only to the parser driver prints two markers per parser invocation, before the first reader, and none for ordinary. The ordinary trace stays 99,10,20,30,41.
* **Cold** constructs both choices and both binds without a live parser or invocation supply. It prints only 9. Reader uses the five fresh sessions below. **Direct** replaces only the helper call with the two infix binds. This control agrees independently.
* **Faults** uses [two checked categories](faults.diff) at one final invocation. An initial throw on b reaches 203. On ar and ab the middle step prints 41, cleans up with 45 and reaches 107. Neither the last step nor fallback runs. Output 88 belongs to the test harness's untouched UInt64 destination. No Boolean was published. A successful middle step still cleans up before `as_bit`.

| Input | Reader visits with offsets | Outcome |
| --- | --- | --- |
| r | a(0), b(0), fallback(0) | true at 1 |
| r with empty false | a(0), empty(0), read_r(0), as_bit(1) | false at 1 |
| ar | a(0), read_r(1), as_bit(2) | false at 2 |
| br | a(0), b(0), read_r(1), as_bit(2) | true at 2 |
| ab | a(0), read_r(1) | committed, r expected at 1 |

All successes in this table consume. Markers 10,20,30,40,50,60,70 add the current cursor to the reader number. The bit test prints its actual input too. A row then contains the pcl outcome code, cursor, destination, any observed diagnostic and 99. An exception leaves residual session state, which is independent of the handler marker.

### Scope of the 96 observations

[model.py](model.py) compares an independent recognizer to two sequential steps on the twelve one- and two-byte inputs over a,b,r. Each varies b versus empty false, a required y and whole-arm attempt. Losing the first step's consumption changes 18 predictions. Losing the second's changes 21. Those two counts are model mutations.

* **Ready** runs all 24 cases without y or attempt through both imported choices. **Suffix** runs the other 24 unattempted cases through both choices with a [third imported bind](End.inc) before the fallback. On ar the y miss commits at 2 even though the bit test succeeded empty.
* **Try** and **TrySuffix** complete the 48 attempted cases through both imported choices. The [six-line rewind driver](Rewind.inc) catches the propagated rejection *inside* attempt and reissues it afterwards. The receiver runs changed and an explicit final action. Try adds a successful empty identity on delivered bits. TrySuffix requires y instead. A failure in changed skips either step. In these four 24-case runs all ready actions are prepared before sessions start.
* **Wrapped** independently runs all 96 on actual pcl sessions. The inner choice and both binds are the same imported operations. The [20-line wrapper](Decorate.inc) invokes changed explicitly, sequences y with `continue_with` when requested and applies `attempt` to that complete arm. Its outer operation is pcl's ordinary `ordered_choice`. The ready result is still constructed but stays idle here. On ab with attempt the fallback starts at 0 and ends at 1. This version needs no new operation head or identity step.
* **Focus** observes changed alone. The two misses retain a,b at 0. After an empty false on b, failure in the middle retains a,r at 0. On ab it retains just r at 1. **Hints** changes the middle to empty success on the empty path. The two empty steps carry a through to the later y failure at 0.

The free generic factory version of the rewind adapter stops at 110:21 on `wrapped(changed,after)`. In this profile the paired delivery driver becomes available when specializing a required operation. [Scope.cod](Scope.cod) is a five-line **test fixture** to reach that path. It lives in a separate private library root, with one concrete implementation reusing the two-delivery shape. It supplies no additional evidence to twice. This costs 43 extra library lines including the new head, import, second receiver and rewind driver. It leaves a standalone unary action-valued attempt combinator open.

### Where rejection stops

[Boundary.inc](Boundary.inc) installs a short-lived synchronous `@reject` guard around each child. The child first records the ordinary outcome and diagnostic. A rejected supplier cannot write its lexical delivery. The guard returns to the active pcl boundary so `continue_with` can merge eligible hints and retain consumption before rejection propagates outward. Choice retries only empty rejection. Checked exceptions leave by the ordinary exception path.

**AdaptedMatrix** instead lets the historical scalar leaves return false or zero on misses. The driver checks the session before using a delivery or returning it to the caller. This adapter also agrees on 96 cases. It assumes a leaf always records its outcome. In the losing [scalar control](Scalar.inc), passing both placeholders while retaining consumption changes **68 actual traces**, as predicted. Replacing only the new parser bind with ordinary nesting also loses commitment on ab even when the leaves use synchronous rejection.

The cc0b756 compiler runs the historical ordinary and [guarded payload](../generic-action-architecture/PacketsTwice.diff) cases. The latter already guards the decimal and sequences the payload. The two later conversions run only on successes. With ordinary nesting behind the scalar reader on r, a,b,read_r,as_bit run and the result is empty false at cursor 1. The new library body itself first stops on that compiler at Alternative.cod 32:1 during generic interface publication.

## Evidence, lifetime and limits

The private patch extends the existing two-supplier body shape. One niladic call writes a tagged intermediate. The second supplier must project the same lexical binding through its checked sum arm and feed that value to a unary field. The checker closes the saved parameter against the selected member, checks both signatures and their effects, and limits the intermediate to a scalar. The lowering path keeps the two written absence sites. A driver entering the second child first and one dropping the second child independently trap at the corresponding case. Substituting a different local, reading the final result as input, exchanging the scalar type or calling the wrong field rejects. Arbitrary generic bodies remain outside this profile.

Wrong continuations at either step and missing parser evidence report 101:22. Removing ordinary evidence reports 131:21. [Choose.cod](Choose.cod) attempts choice under Monad alone. Its application fails at 101:22 even with Alternative available at the caller. Changing only the requirement and import to Alternative works. Omitting either handler reports 83:13. All seven checking and provider negatives recover to the independent later declaration with incomplete status 8. The ordinary rejection record lets the checker skip dependent uses without fabricating a result. Hosting stops at the first error. Missing invocation supply is checked separately. Rejected providers leave no files.

**The borrowed intermediate remains open.** [MiniBind](../bind-lifetime/MiniBind.cod) stops at 15:20 with the bundled generic profile, and at the same site with the experimental head and an unsupported import signature. A niladic action returning even a one-slot view stops at 10:18. The [full Parsed result](../bind-lifetime/Full.inc) stops at its annotation at 59:18, or 60:18 with the same-owner spare. The concrete receiver variant that returns `readOne(@live)` cannot establish its promised result owner at 50:12.

An ordinary lexical handoff and the [concrete scoped receiver](../bind-lifetime/Receiver.inc) both give 18 for the spare at 8, then 15 for the spare at 5. The [scalar adapter](../bind-lifetime/Scalar.inc) returns 12 both times because it looks up the original node. The instrumented forms also preserve 41 on each of four failure paths. General view delivery requires a lexical destination with the original component owners and a synchronous borrow by the continuation. A word or a regional sum containing the view cannot preserve that contract.

## Costs

[Bind.inc](Bind.inc) adds 31 lines for the selected bind and its receiver. The private boundary grows from 18 to 36 lines. The caller's three grammar lines are independent of the nine-line helper, 15-line vocabulary, 16-line ordinary provider and test instrumentation. The 20-line direct wrapper and the 43-line ready rewind adapter are alternatives. Both use ordinary pcl rollback and commitment. No grammar name appears in the compiler patch.

For Reader, construction creates five leaves and four regional pairs in G, with no invocation. Each pair holds two 16-byte stored action fields, each carrying locator and tag. The active controller is supplied separately. Each invocation of a parser bind creates two four-word supplier descriptors plus two two-word lexical deliveries. That is 96 bytes of explicit temporary storage at this width before the called suppliers' own slots and ordinary frame costs. Choice uses one delivery, for 80 bytes on the same basis. A successful bind enters two child suppliers. A rejected first step leaves the second idle. No action receiver is rebuilt at session entry. The ready rewind variant adds an end action and another pair. The observations cover default width and scalar intermediates.

The compiler patch adds 132 lines and removes 35 across five private files. With equal-length base and test prefixes, GNU `size -A` reported 129,622,725 and 129,721,669 executable `.text` bytes (+98,944) and 5,169,592 and 5,172,760 `.rodata` bytes (+3,168). Paths in diagnostics can affect read-only data. The following Linux x86-64 measurements include reachable library bodies and observers. The generated input schedules contribute to the larger objects.

| Client | CoD lines | Object .text bytes |
| --- | ---: | ---: |
| TraceUse, either compiler | 26 | 7,427 |
| Legacy scalar, base | 108 | 592,163 |
| Legacy scalar, test | 108 | 592,179 |
| Reader | 110 | 603,643 |
| Direct binds | 110 | 603,659 |
| Both interpretations | 135 | 611,491 |
| Ready | 129 | 611,067 |
| Suffix | 138 | 617,819 |
| Try | 138 | 620,443 |
| TrySuffix | 139 | 621,819 |
| Wrapped | 221 | 662,363 |
| Concrete spare receiver | 111 | 610,623 |
| Scalar spare adapter | 98 | 611,015 |

The compiler emits closed scalar methods and synchronous supplier entries from the selected CoD definitions. No external generator replaces calls to twice. These figures measure complete objects, with no per-call latency claim.
