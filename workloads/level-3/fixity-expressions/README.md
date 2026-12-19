# Cost formula expressions

> **Current private replay.** Token and term choice retry after consumption. Optional suffix and explicit lookahead probes have independent rules. See [the staged library and comparison](../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/fixity-expressions).

A declaration spells `cost name = expression`. Terms are names, quoted text, named calls or parenthesized formulas. Calls accept zero or more comma-separated expressions. A `#` comment at a trivia position extends to LF or EOF. The host supplies the operator ranks and associativity at runtime. The parser uses the original bytes for half-open declaration and expression spans. A line break or EOF completes the declaration. An invalid declaration yields a diagnostic and recovery continues on the next line.

The [Haskell reference](Reference.hs) uses Megaparsec 9.8.3 and `makeExprParser` from parser-combinators 1.3.0. The author supplies the recursive term, maps the runtime table to `InfixL`, `InfixR` and `InfixN`, and wraps declarations in `withRecovery`. `makeExprParser` handles recursive operator binding, including the scope of the operator expectations shown by the closing delimiter.

With the pinned packages available to GHC, run the reference from the repository root. Set `stage` to a writable directory for generated files.

```sh
workload="$PWD/workloads/level-3/fixity-expressions"
ghc -Wall -Werror -package megaparsec -package parser-combinators -package text -package transformers \
    -outputdir "$stage/reference-objects" -o "$stage/reference" "$workload/Reference.hs"
"$stage/reference" "$workload/precedence.cost" "$workload/valid.cost" "$workload/recover.cost" \
    "$workload/names.cost" "$workload/keyword.cost" "$workload/calls.cost" "$workload/call-conflict.cost" \
    "$workload/trivia.cost" "$workload/comment-only.cost" "$workload/optional-call.cost" \
    "$workload/declaration-head.cost" "$workload/missing-close.cost"
"$stage/reference" --flipped "$workload/precedence.cost"
"$stage/reference" "$workload/quoted.cost" "$workload/quoted-utf8.cost"
```

| Input | Reference result |
| --- | --- |
| `a+b*c`, usual ranks | `+(a, *(b, c))` |
| Same source, ranks of `+` and `*` exchanged | `*(+(a, b), c)` |
| `(a+b)*c` | `*(group(+(a, b)), c)` |
| `a+b+c` | `+(+(a, b), c)` |
| `a^b^c` | `^(a, ^(b, c))` |
| `((x))` | `group(group(x))` |

In `recover.cost`, these are the original error offsets and structured items. The reference prints token bytes as decimal numbers. Recovery reaches `cost later = a*b+c` at `[55,73)` with tree `+(*(a, b), c)`.

| Offset | Unexpected | Expected tokens | Expected labels |
| --- | --- | --- | --- |
| 16 | `<` | `*`, `+`, `^` | call arguments, end of declaration |
| 36 | `)` | | term |
| 54 | LF | `*`, `+`, `<`, `^` | call arguments, closing parenthesis |

In [missing-close.cost](missing-close.cost), a group lacks `)` at LF 15 and another at EOF 53. Both errors expect `*`, `+`, `<`, `^`, `call arguments` and `closing parenthesis`. Recovery retains `cost later = (a+b)*c` at `[16,36)`.

The reference parses `min(base, fee) + tax` as a call on the left of `+`, accepts `rate()`, and preserves both the nested call and the grouped product in `min(rate(), (a+b)*c)`. The argument rule applies `sepBy` to the same recursive expression parser. [Haskell term](Reference.hs#L113-L150) · [Call input](calls.cost)

| Input | Offset | Unexpected | Expected |
| --- | --- | --- | --- |
| `min(a b)` | 110 | `b` | `*`, `+`, `,`, `<`, `^`, call arguments, closing parenthesis |
| `min(, a)` | 132 | `,` | closing parenthesis, term |
| `min(a, )` | 158 | `)` | term |

Recovery reaches the later declaration at `[160,178)`. The [conflict input](call-conflict.cost) checks a second `<` at byte 23 and a missing operand at byte 48. Recovery reaches the later declaration at `[52,70)`.

The quoted-argument reference uses `manyTill` to read text through a closing quote. It checks UTF-8 in raw runs and decodes quote, backslash and newline escapes. The first fixture accepts `"north depot"` at `[20,33)` and decoded `café` with escaped quotes and a backslash at `[65,81)`. It reports only `escape code` at byte 106, then `closing quote` and `quoted character` at LF 138. The later declaration survives at `[139,159)`. The UTF-8 fixture rejects a literal FF byte at 20 and a partial scalar at 46. Recovery reaches `[50,82)`, with a literal `#`, a decoded LF and an empty quoted argument. [Quoted input](quoted.cost) · [UTF-8 input](quoted-utf8.cost)

## CoD comparison

The CoD declaration scans `cost name =` and calls `formula`. It publishes the completed tree only after `formula` accepts a line break or EOF. The hosted caller selects two different rankings of `+` and `*` for the same input. The parser borrows an immutable grammar, reads the indexed source, and constructs `Name`, `Quoted`, `Call`, `Group` and `Binary` nodes in the independent result owner. Their spans index the original source revision. [CoD declaration](CostFile.cod) · [Expression type and constructors](Expressions.cod) · [Hosted caller](IndexedCosts.cod)

The Haskell term uses labelled choice over a recursive group, quoted text and a named atom. The CoD composer peeks at the opening byte to select the group or quote and otherwise asks the named rule to parse the term. It supplies trivia, the recursive expression and its `group_node` constructor to `pcl.parenthesized_expression`. The numeric term makes the same group-or-leaf choice with its own number scanner and Group constructor. In both CoD clients, the shared group operation commits after the opener, completes the close diagnostic and keeps the delimiter span separate from trailing trivia. [Haskell term](Reference.hs#L113-L150) · [Cost term](CostParser.cod#L11) · [Numeric term](../authored-operators/NumericTerms.cod#L71-L92)

The Haskell identifier pairs `satisfy` with `takeWhileP`. The cost and manifest grammars pass their first-byte and continuation predicates to `pcl.take_byte_run` with a writable `ByteSpan`. The returned cost grammar holds one readonly identifier rule shared by declaration heads and recursive expressions. The child scans once, before trivia. The declaration copies the offsets. The expression uses the span when it builds a bare `Expr.Name` or finishes a Call. The [tabbed input](token-spans.cost) checks `lookup` at `[13,19)`, its Call at `[13,38)` before the trailing comment, and `fee_3` at `[30,35)`. A bad term at byte 57 recovers to the EOF-terminated declaration at `[59,79)`. [Haskell identifier](Reference.hs) · [Cost child](CostTokens.cod) · [Expression adapter](NamedTerm.cod) · [Manifest identifier](../transfer-manifest/ManifestTokens.cod#L18-L25)

In [the strict parser](CostFile.cod) and [the tooling parser](Tooling.cod), `take_cost_trivia` plays the role of the initial Megaparsec `horizontalSpace`. It uses `pcl.take_line_trivia` with spaces, tabs and `#` comments. The strict parser follows it with a declaration. The tooling parser follows it with the entire choice of `return` or `cost`. Both use `continue_with` so the choice can try each keyword at the same position before indentation commits the result. Trailing `skip_cost_trivia` preserves the previous token’s outcome.

Run the reference on [leading.cost](leading.cost) with and without `--tooling`. Both report the unknown declarations at 0 and 11. A comment alone still requires a declaration at LF 34. Strict parsing expects `cost` and reports the unexpected bytes `[34,38)`. Tooling also expects `return` and reports `[34,40)`. Looking across LF leaves recovery at that LF. Both retain the next declaration `[37,55)` with the tree `a+(b*c)`.

The Haskell keyword composes `string` with `notFollowedBy` and `try`. Both CoD grammars use `pcl.match_keyword` with their identifier-continuation predicate. The cost fixture locates `l` in `costly` at `[4,5)` with an empty expected set, accepts the declaration at `[17,31)`, and reports the short `cos` at EOF with the literal `cost` expected. [Haskell declaration](Reference.hs#L155-L164) · [CoD declaration](CostFile.cod) · [Keyword fixture](keyword.cost)

For [identifier-policy.cost](identifier-policy.cost), run the reference with its default settings and with `--no-underscores`. Both grammars report `_` at byte 4. The default keyword guard leaves the expected set empty and the parser accepts three later declarations, including `rate(fee_3)` with argument `[53,58)`. The restricted guard accepts `cost` and the declaration head reports `declaration name` at the underscore. That grammar also expects `=` at byte 23 and reports the call boundary expectations at byte 56 inside the recursive argument. Both retain the final empty call in declaration `[60,79)`.

The reference sequences the `cost` keyword, the labelled name and the `=` byte. CoD uses `pcl.continue_with` to carry the keyword's commitment and `pcl.expect_chunk` to report the missing literal. Both grammars expect only the `=` token on `?` at `[10,11)` and at EOF 46. Recovery preserves the declaration `[16,36)` with the tree `*(group(+(a,b)),c)`. [Input](declaration-head.cost) · [Haskell head](Reference.hs#L166-L173) · [CoD head](CostFile.cod#L11)

The [Megaparsec production](Reference.hs#L123-L164) supplies a term and a fixity table to `makeExprParser`. Groups and arguments recurse into `expr`. Only a declaration asks for `lineEnd`.

The [CoD production](CostParser.cod) supplies its trivia and scanner once to `pcl.expression_phrase`. Its construction step calls `build_terms` with the atom, group and binary actions, then `build_arguments` with actions to open, append and finish a list. The grammar chooses where to finish.

- `parse_expression` leaves the delimiter in the input. Groups and call arguments use the operator expectations on their own exit when checking a close or comma. The tooling initializer can recover a missing expression before checking the line.
- `formula` uses a private exit for a complete declaration or tooling return. The scanner leaves LF unconsumed. The parser checks LF or EOF, clears a rejected draft and skips building unused expectations at a confirmed stop. If the index lacks a covering row, the grammar uses `parse_expression` and checks the line separately. A past of zero is valid for a blank first line.

[Numeric grammar comparison](../authored-operators/README.md#indexed-cod-formulas)

The [Haskell rule](Reference.hs#L150-L160) labels the entire optional call and uses `sepBy` for arguments. The [CoD rule](NamedTerm.cod) scans the identifier once, saves its span before trivia and uses `pcl.continue_with` to sequence a labelled optional `(`. The optional step completes before the first argument. `Absent` builds a Name and keeps the `call arguments` hint. `Failed` ends the rule. Only `Present` sets `step.call` and `step.name_past`. The library then opens a draft, checks each full expression for progress and gives the builder each argument before testing the separator. The rule records the end of the Call just after `)`, including for `rate()`.

In [optional-call.cost](optional-call.cost), both parsers include `call arguments` at bytes 21 and 55 after a bare name and omit it at 86 after `rate()`. A comma requires another argument. At byte 124 and at the inner `)` of `max(min(rate(), ), tax)` at 153, the only expectation is `term`. Recovery preserves `cost later = subtotal+rate()` at `[161,189)`.

The quoted production supplies a closer and a text contribution to `pcl.repeat_until`. The shared operation tries the closer first, checks that a successful contribution advances, and combines the two empty failures at a bad boundary. The grammar owns its escape table and UTF-8 validity. Like the reference's `lookAhead (takeWhile1P …)`, `look_ahead` around `take_byte_run` captures a private span and keeps the cursor at its start until the builder accepts the bytes. The item supplier appends validated raw runs and decoded escapes to the enclosing rule's private builder. Only if bulk validation fails does the rule use `pcl.read_rune` to locate the bad scalar. This scan leaves the builder untouched. The rule snapshots an immutable `String` into the result owner after the closing quote. The span includes both delimiters and ends before following trivia. [CoD text production](QuotedText.cod) · [CoD result constructor](Expressions.cod) · [Megaparsec reference](Reference.hs)

The returned cost rule holds separate readonly references to the identifier and quoted-text rules in its grammar region. The identifier configures which bytes can continue a name. The quote configures how many unexpected bytes to show on a bad escape. The two productions write to the same typed expression slot using the current parse and result owners. The hosted cost grammar dispatches using the opening byte. A separate choice client takes both children from the returned rule, saves them in a typed pair, and uses `pcl.ordered_choice` through the pair's generic procedure. Its name branch passes the offered identifier child to `named_head`. The control uses the ordinary `expression_arguments` entry to exercise departure from its argument supplier. The child keeps its grammar owner, and the argument supplier receives loans in the current result and parse owners. [Choice client](CheckTermChoice.cod) · [Generic procedure](reusable-rule/PairChoice.cod)

The reference uses Megaparsec's `Lexer.space` for horizontal space and line comments. The CoD grammar supplies a space/tab predicate and `#` to the shared `pcl` trivia scan. The call span is `[13,22)` before its comment. A comment after a comma leaves LF at byte 90 with only `term` expected. Recovery reaches the declaration at `[91,111)`, whose comment reaches EOF. A comment-only line still requires `cost` at LF 14 and recovery reaches `[15,33)`. [Trivia input](trivia.cost) · [Comment-only input](comment-only.cost)

The CoD source parser uses `pcl.repeat_to_end` for the sequence of declarations. Its item runs the declaration and its LF recovery. The indexed line table serves recovery. The driver creates the session with `fresh_run`. For `recover.cost` it calls `session.finish_diagnostics(issue)`, overwrites the working offset with 999 and checks that `bundle.visit()` still delivers 16, 36 and 54 in order. The other cases use the completion observer from `run_in`. [CoD source parser](IndexedCosts.cod) · [Megaparsec source parser](Reference.hs#L166-L169)

Use the [transfer manifest source-driver setup](../transfer-manifest/README.md) through `chmod +x "$stage/link"` to prepare the archive and linker wrapper. Run the checked booter with that same stage.

```sh
repo=$PWD
export PCL_WORKLOAD_CLANG="$repo/.deps/llvm/bin/clang"
cd workloads/level-3/fixity-expressions
CC="$stage/link" TMPDIR="$stage" "$repo/build/checked/bin/cod-booter" \
    --run IndexedCosts.cod "$stage/source-driver.a"
```

Expect twenty-five lines containing `1`. The first fifteen cover the ranks, recovery, valid, name-token, keyword, call, conflict, trivia, quoted, optional-call, declaration-head and missing-close cases. Four entries cover tooling and one strict parse of the same input. The twentieth entry checks the tabbed token spans. The next entry runs two independent files with one grammar. The next two use the same identifier-policy input with different returned grammars. The final two run [leading.cost](leading.cost) in strict and tooling modes. Each result checks both 32-bit and 64-bit owner widths. The observers compare accepted trees after the run owner has closed and compare the recovery diagnostics while the run remains live. The name-token file accepts `item_2` at `[14,20)` and `fee_3` at `[23,28)`, reports `term` on `9` at byte 43, and recovers to the declaration at `[49,67)` ending at EOF. [Name-token input](names.cost) · [Observers](Observations.cod)

The [grammar factory](CostGrammar.cod) fills the spelling and rank tables before it returns the owning region. The driver's [two-file check](IndexedCosts.cod) constructs it once before opening either source and lends the same readonly entry into both calls. The first run on `recover.cost` checks diagnostics at 16, 36 and 54 and retains `(a*b)+c` in declaration `[55,73)`. The fresh run on `valid.cost` checks four clean declarations, including `(a+b)*c` and `((x))`. The check traverses the clean trees again after closing both parse regions and releasing the recovered result. Their spans resolve against the live clean revision. The Megaparsec reference above parses the same two files with one vocabulary.

On Linux, repeat the hosted run with the movement observer. The valid, call, quoted and missing-initializer cases grow the result region after the run owner closes. Expect two lines reading `result region moved` before the fourth, seventh, eleventh, twelfth and sixteenth `1`. The readonly observers then check the trees, nested lists, decoded text and spans at the new backing addresses. [Movement observer](observe_move.c)

```sh
"$PCL_WORKLOAD_CLANG" -c observe_move.c -o "$stage/observe_move.o"
cat >"$stage/link-observe-move" <<'SH'
#!/bin/sh
exec "$PCL_WORKLOAD_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "$@" "$PCL_MOVE_OBJECT"
SH
chmod +x "$stage/link-observe-move"
CC="$stage/link-observe-move" PCL_MOVE_OBJECT="$stage/observe_move.o" TMPDIR="$stage" \
    "$repo/build/checked/bin/cod-booter" --run IndexedCosts.cod "$stage/source-driver.a"
```

The [strict declaration](CostFile.cod) keeps a local `const ref head = make CostHead { ... }` and lends it to the next step after leading trivia. The binding stays fixed. The step writes the name and declaration offsets through the borrowed record. The caller publishes them only after the formula and line boundary succeed. [CoD v0.3.0 direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Calls.md#direct-lexical-access) · [Binding and access](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Storage.md#binding-access-and-placement)

Run [CheckHeadCapture.cod](CheckHeadCapture.cod) with `--check-declarations` and `--run` without the archive. Expect `41` twice. A nested helper and direct field write update one draft. An exception skips publication and leaves both completed writes visible. A subsequent keyword failure skips a different write. Both modes reject [ReadonlyHead.cod](ReadonlyHead.cod) at the writable call because `ref head:const Head` makes the target readonly.

Run [CheckRetainedLeaf.cod](reusable-rule/CheckRetainedLeaf.cod) with the movement wrapper and without the source-driver archive. A readonly formal projects the imported rule's required leaf. The callback grows the same backing after the local binds the leaf. Expect `result region moved` before `41` and again before `59`. Both declaration and hosted checking reject an [edge from a different owner](reusable-rule/WrongOwner.cod) and [passing the readonly leaf to a writable formal](reusable-rule/Writable.cod).

Run [CheckProjectedHere.cod](reusable-rule/CheckProjectedHere.cod) without the source-driver archive. The imported procedure receives the projected child and parent under one owner role, and offers a separate output to its callback. Expect `41` and `59`. [WrongProjectedOwner.cod](reusable-rule/WrongProjectedOwner.cod) uses a genuinely different parent and rejects in both modes. [WrongIdentifierResult.cod](WrongIdentifierResult.cod) passes an expression slot directly to the identifier child and fails the nominal argument check.

Run [CheckTermChoice.cod](CheckTermChoice.cod) without the archive and expect two lines containing `1`, one per owner width. One returned grammar drives seven fresh runs. The `label` supplier uses the saved pair and result slot directly. With the movement wrapper, expect `result region moved` before each `1`. The result backing moves inside the label before the quoted branch writes through the captured slot. An absent quote tries the name once. A bad escape commits at the `q` with only `escape code` expected, skips the name and leaves the result empty. At EOF immediately after the opening quote, the expected set contains `closing quote` and `quoted character`. EOF after a backslash expects only `escape code`. Both failures skip the name and leave the result empty. The quote and escape parsers use `continue_with` after the opener and backslash respectively. Each branch can call `reject_token` for its local failure without setting the enclosing consumption class. At an invalid start the outer label leaves only `term` expected. The successful quote grows its builder while appending the second raw run. The decoded text is read again after the other result region and all seven run regions have closed. Its raw span ends at byte 57, and the cursor advances over the tab to byte 58. [WrongTerm.cod](WrongTerm.cod) passes a slot for a different nominal result to the quoted rule.

The last run on `a(a` stops when the list asks for its first argument. The single-brace supplier returns byte offset 2 from `stop_at_argument`, skipping the rest of the call. The check observes one `finally`, no published declaration, no registered diagnostic and an empty draft after the parse region closes. [CoD v0.3.0 direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Calls.md#direct-lexical-access)

Run [CheckRetainedPair.cod](reusable-rule/CheckRetainedPair.cod) with the movement wrapper and without the archive. The caller closes an imported generic pair over the actual identifier and quoted-text rules, then binds a readonly alias for each required child. Expect `result region moved` before each `117`. The two children retain their own field types and resolve against the current grammar backing. [WrongPairTarget.cod](reusable-rule/WrongPairTarget.cod) exchanges the nominal type of the left child within the same owner. [WrongPairOwner.cod](reusable-rule/WrongPairOwner.cod) supplies the right type from a different owner. Both reject in declaration and hosted checking.

Run [CheckPairSuppliers.cod](reusable-rule/CheckPairSuppliers.cod) with the same movement wrapper and without the archive. At each width the first run moves the grammar backing inside `label`, before the choice uses the captured pair. The observer prints `result region moved` and fallback produces `117`. A separate grammar first prints `100` for left-only success. Its next run moves the backing between the two choice suppliers and again produces `117`. A return from the left supplier crosses the label, prints cleanup marker `800` once and delivers `91` to the caller.

After `./build.sh`, run `build/bin/cod-booter --check-declarations workloads/level-3/fixity-expressions/IndexedCosts.cod` from the repository root. This checks the readonly diagnostic and result loans used by the imported observers.

Run [CheckLabelledRefusal.cod](reusable-rule/CheckLabelledRefusal.cod) without the archive. The left supplier returns empty failure, then the bounded run owner refuses the choice snapshot. At each width, cleanup prints `800` once before the allocation handler prints `41`. The handler checks that the right supplier never entered and the original issue is still live.

Run [CheckImportedSlot.cod](imported-slot/CheckImportedSlot.cod) with the movement observer and no source-driver archive. The caller populates a `ResultSlot[Atom]` before the imported procedure receives it. The procedure invokes a supplier that grows the same result owner, then clears through its own formal. Expect `result region moved` followed by `1` at each owner width. Both declaration and hosted checking reject [WrongMember.cod](imported-slot/WrongMember.cod) at the call because the selected member is different and [ReadonlySlot.cod](imported-slot/ReadonlySlot.cod) because the slot is readonly.

Run [CheckLocalOffer.cod](local-offer/CheckLocalOffer.cod) with the movement observer and no source-driver archive. The first two runs invoke the supplier directly. The next two forward it to the imported generic [offer](local-offer/Offer.cod) with no inline callback. Each pair prints `41` then `59`, each preceded by `result region moved`. The supplier reads the diagnostic in the parse region, grows the result region and writes through the offered slot. The caller reads that slot after the parse region closes.

[WrongOfferMember.cod](local-offer/WrongOfferMember.cod) and [WrongOfferOwner.cod](local-offer/WrongOfferOwner.cod) reject at direct invocation. At the forwarding call, declaration and hosted checks reject a [different member](local-offer/WrongForwardMember.cod), a [different owner](local-offer/WrongForwardOwner.cod), a [writable demand on a readonly diagnostic](local-offer/WrongForwardWritable.cod) and [non-void feedback](local-offer/WrongForwardFeedback.cod).

Run [CheckImportedOffer.cod](imported-offer/CheckImportedOffer.cod) with the same movement observer. The imported operation offers a closed product slot and then a diagnostic in a separate parse region. The caller infers both receiver types from the imported signature. It reads `41` and `59` after each parse region closes, with a result-region move before each write. Declaration and hosted checking reject [MissingReceiver.cod](imported-offer/MissingReceiver.cod) for the receiver count and [WrongReceiverType.cod](imported-offer/WrongReceiverType.cod) for a distinct member of the same layout, even though the supplier does not use the receiver.

Standalone checking of [ForeignChild.cod](ForeignChild.cod) and [WrongChild.cod](WrongChild.cod) rejects the initializer at `child = child`. The first child belongs to a different region. The second has the same leaf fields as `Name` and belongs to a different nominal sum.

### Imported predicates and callable checking

From the checkout run `bash workloads/level-3/fixity-expressions/check-callables.sh build/checked/bin/cod-booter`. The script checks each caller with `--check-declarations`, `--emit-c-provider` and `--run`. Each accepted program has its own expected output. Rejections check the diagnostic at the use or the invalid declaration. The script uses the default compiler pointer width and needs no source-driver archive.

| Caller | Observation |
| --- | --- |
| [CheckPredicateArguments](CheckPredicateArguments.cod) | `1 0 0 1` on separate lines. Both predicate positions, the renamed selection and the runtime choice affect the answer. |
| [CheckPredicateExits](CheckPredicateExits.cod) | `12 41 12 41`. A rejected head skips the faulty second predicate. A fault in either entered predicate leaves the pending Boolean unchanged and the caller runs its defer once. |
| [CheckByteRunSpan](CheckByteRunSpan.cod) | `1 1`. Both arities of `take_byte_run` check the scanner's real loans, the line boundary and preservation of the previous cursor and span on failure. |

One client uses the same helper through a renamed re-export and directly. The first success must leave the fourth argument of the next call subject to checking. Other modules vary one- and two-byte signatures independently of the return expression. A function calls the renamed import with a constant, local-binding or conditional body in the provider. The invalid predicate arguments differ in parameter type or callable kind. Two overloads test selection before a bounds failure and a wider successful call. A third introduces an ambiguity. A bad return in the selected method must remain an error with the wider overload available. Finally a generic body with an unavailable member is harmless while unused and must fail at a demand.

See CoD v0.3.0 [Callable selection and storage](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Calls.md#callable-selection-and-storage) and [Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Calls.md#incoming-bindings-and-checked-departures).

### Keyword and hint controls

Run `CheckKeywordState.cod` the same way. It prints `1` at each width and checks the unchanged entry cursor on a rejected prefix, the distinct diagnostic offset, an accepted delimiter, and the empty and consuming successes at EOF. Its failing predicate verifies that the operation skips the predicate on a short match and at EOF. [Keyword state witness](CheckKeywordState.cod)

Run `CheckOptionalHints.cod` the same way. It prints `1` at each width after checking that both expectations survive an empty fallback. A hidden or relocated left failure contributes no expected item, a custom left failure contributes no hint, and a consuming right branch carries its own expectation. [Choice witness](CheckOptionalHints.cod)

Run `CheckLabelHints.cod` with `--check-declarations` and `--run`. It needs no source-driver archive and prints `1` at each width. With both direct invocation and diagnostic-aware sequencing, an earlier comma hint survives when the suffix is relabelled, hidden or hint-free. A rejection requesting three bytes from a two-byte input reports both available bytes. Relabelling replaces only the child token, and hiding it leaves the earlier comma. The check also covers consuming success, a relocated failure, a committed failure, an empty expected set and a custom diagnostic. [Label witness](CheckLabelHints.cod)

Run [CheckOptionalCall.cod](CheckOptionalCall.cod) the same way. It prints `1` at each width. A child that consumes `(` and then fails returns `Failed` at byte 1. Under `attempt`, the same child returns `Absent` at byte zero and leaves its farther error out of the hints. A successful empty child returns `Present`. The rollback grows the run region before writing through the retained run, then discards the tentative publication and registration while retaining the earlier diagnostic. A separate label writes to the original cell after its root is rebound and its backing moves. With the shared movement observer, expect two `result region moved` lines before each `1`.

Run [CheckLinePast.cod](CheckLinePast.cod) with `--check-declarations` and
`--run` without the archive. Expect five lines of `41`. The cost grammar
and the [counted payload](../transfer-manifest/InlineFrame.cod) use
`try_line_past(source, lines, offset, past)` to find the byte offset of
LF or EOF. For `a\n\n界\n`, bytes 3 through 6 share the boundary at 6.
The empty final line has boundary 7. Both an empty indexed source and
an initial LF have a valid boundary at zero.

A missing row or gap leaves `past` unchanged. The cost grammar then uses
the ordinary expression parser and checks its delimiter directly.
Recovery requires a covering row. On a miss it leaves the cursor and
registered diagnostics unchanged and reports `EmptyFailure`.

Run `CheckLineTrivia.cod` the same way. It prints `1` at each width. It checks a partial comment prefix at a supplied limit, a complete comment ending at the limit or LF, disabled comments and invalid bounds. A predicate departure preserves the cursor and live decimal hint. Advancing trivia discards the hint. At the same offset, `session.move_cursor` and `session.finish_error` preserve it while `session.restore_choice_entry` clears it. [Trivia state witness](CheckLineTrivia.cod)

Run `CheckRegionalText.cod` the same way. It prints `1` for each of two region widths after checking empty text and text with an interior NUL. After both snapshots, `builder.append("界1234")` takes the buffer to ten bytes. A second binding selects the same builder for `builder.append(mirror)`. Each half of the resulting twenty bytes must still match the original ten. The test grows the result region before reading all three snapshots. [Regional text witness](CheckRegionalText.cod) · [Force buffer movement](../../level-2/knowhow/README.md#observing-writer-growth-and-refusal)

## Tooling recovery

For a bad declaration or statement, both grammars use
`pcl.with_line_recovery`. This plays the role of Megaparsec's
`withRecovery recover` around the declaration. The parser resumes
after the line containing the current cursor and reports the original
error. [CheckLinePast](CheckLinePast.cod) checks the difference between
a missing index row, which leaves the failure in place, and an indexed
EOF, which allows registration without advancing.

Both [strict declarations](CostFile.cod) and [tooling statements](Tooling.cod) use `pcl.continue_with` after a successful prefix. The keyword or declaration head commits the expression. For an initializer the next step includes recovery and the line boundary. The boundary can complete a pending operator diagnostic or accept a zero-width insertion at EOF. Only a successful combined result publishes a root.

The tooling entry shares the cost declaration prefix and expression grammar with the strict entry. At LF or EOF immediately after the prefix and trivia, `pcl.with_recovery` passes the original missing-term diagnostic into the initializer handler. The handler registers the error, puts a `Missing` initializer in the result owner and returns an empty success. The enclosing declaration consumes the terminator. A started expression that fails keeps its diagnostic and is skipped through the ordinary line recovery. [CoD tooling grammar](Tooling.cod) · [Megaparsec recovery handler](Reference.hs#L210) · [Strict grammar](CostFile.cod)

The [Megaparsec handler](Reference.hs#L222) compares the expected set with `Set.singleton` for the label `term`. In CoD the same test is `original.expects_only(Label:Expectation, term_label())`. Repeating the label still leaves one distinct expectation. A token spelled `term`, a second label with different bytes or a custom failure rules out this recovery. The grammar checks the entry position and line boundary separately.

[Run the label edit](check-terms.sh) from a built checkout with the reference packages on the GHC package path. The script changes [one shared CoD label](NamedTerm.cod) and [one Haskell label](Reference.hs#L123) to `operand` in a private copy. It updates the independent observers and checks the original and edited grammars. A third run deliberately tests for the old label in recovery. Only observations 16 and 18 drop to 32, and Haskell loses the same three missing children. Strict diagnostics stay the same as for the edited grammar.

The missing-initializer fixture retains two `Missing` expressions at `[11,11)` and `[22,22)` and a `Return` at `[23,45)` with the tree for `subtotal+rate()`. The run reports both errors, and the three roots remain observable after the parse owner closes. In [tooling-started.cost](tooling-started.cost), two bad initializers at 24 and 42 leave no cost roots. A bare `return` at EOF expects only `term` at 73. The valid return at `[44,66)` remains the sole root. The EOF case retains a missing initializer at `[10,10)`. The strict entry reports three errors on the first fixture and publishes no roots. [Missing input](tooling-missing.cost) · [Started-expression input](tooling-started.cost) · [EOF input](tooling-eof.cost) · [Tooling observers](ToolingObservations.cod)

Run [CheckExpectedSet.cod](CheckExpectedSet.cod) with the movement wrapper above and no source-driver archive. Expect `result region moved` followed by `1` at each width. Here the moving region is the parse run. Evaluating the spelling grows it after receiver selection. The check also uses a spelling in a separate region, distinguishes expected EOF from unexpected EOF, catches a failure preparing the spelling and calls a competing free function. It checks that `issue.unexpected_at` retains both the expected items and the custom messages while `issue.unexpected_failure` clears them. After reusing the working header, `issue.copy_failure(saved)` restores the saved LF expectation. [WrongExpectation.cod](WrongExpectation.cod) must reject a different enum with the same backing. [BareExpectation.cod](BareExpectation.cod) must reject the unselected bare name.

Run the reference in tooling mode to see both its registered errors and the roots published after each successful line boundary.

```sh
"$stage/reference" --tooling "$workload/tooling-missing.cost" \
    "$workload/tooling-started.cost" "$workload/tooling-eof.cost"
```

## Ownership and depth

Make an empty `ExpressionDrafts[Expr,ArgumentDraft]` for each live phrase in the result region. The builder owns the stack links. The grammar opens or resets the mutable list through `draft`. A completed Call retains its own list and children. Its argument draft can immediately serve a sibling. Keep token, exit, parse state and scratch separate for each active invocation. Publish only on success. On failure clear the tentative result and discard that workspace. The next declaration starts with empty drafts. The grammar and scanner retain no callback.

The [library loop](../../../booter/library/pcl/Expressions.cod) reuses a level per unfinished group, argument expression or right operand in the parse region. The result region retains typed partial operands and list drafts up to the deepest simultaneous use. Repetition across declarations can accumulate storage until region release. A private group close can omit unused expectations immediately before consuming the delimiter. At a callback, a conflict or an open exit the parser still builds the expected set. The ordinary recursive combinators remain available. The depth result applies to this loop and its nonrecursive suppliers. Recursive tree evaluation has a separate cost.

Run `--check-declarations CheckPending.cod` and `--run CheckPending.cod`. Expect 41 twice. A restricted result region refuses a nested call while the input is still valid. No choice fallback, root or diagnostic may be published. The same grammar then parses `f(g(a),h(b))` and both argument chains must survive the end of the run. See [CoD v0.4.0 Parser](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md).

## Depth and repeated parsing

[Depth.cod](Depth.cod) and [Depth.hs](Depth.hs) observe the same declarations. The name identifies the generated shape. The parser receives no shape argument. Check every node, span, operator, argument and the end of the argument list. For recovery omit the outermost call closer, check the single error at LF and require only the following declaration to survive. Check the CoD tree after the parse region closes. The dedicated tree walk follows one spine, so it adds no recursive traversal of its own.

Use Linux with a built checkout and set `TMPDIR` to a scratch directory. For the Haskell run use GHC with the packages listed above on its package path.

```sh
cd workloads/level-3/fixity-expressions
for variant in recursive ordinary transfer current handwritten megaparsec; do
    REPEATS=3 ./depth.sh "$variant" 8 32 64
done
STACK_KIB=512 REPEATS=3 ./depth.sh current 1000 100000
REPEATS=3 ./depth.sh megaparsec 1000 100000
```

`recursive` builds the tagged e4e5134 grammar and pcl with the current checked compiler. `ordinary` and `transfer` add the same forwarding procedure around the recursive open-expression call. Both reach an independent transfer before the test, selecting the same graph-wide calling convention. Only the latter forwards the supplier with `effect return`. See [CoD v0.4.0, Explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#explicit-tail-transfer). A direct transfer of the full call with a generic result slot reaches a compiler limit on 58076d8. The forwarding procedure measures a narrower change. Pending calls, grouping and reductions still use the recursive grammar.

Every executable first checks `f(g(x))+a+b^c^d` in a separate process. The calls are nested, the additions group to the left, and powers group to the right. The check follows both subtrees and all spans. A wrong precedence or grouping stops the measurement.

[`handwritten`](FixedFormula.cod) fixes the four cost ranks in source. It uses the same outer declaration grammar, identifier rule, trivia, result constructors, line recovery and driver. The expression reader accepts names, groups, named calls and the baseline `<`, `+`, `*`, `^` operators. It omits quoted text, live changes of precedence and the full expectation union. It checks commitment, the reported failure offset and the single surviving declaration on the missing closer. It shares setup of the cost rule, though it ignores the operator table. Only siblings and left chains iterate at fixed control depth. Calls, groups and right operands recurse. Use a sufficient stack for those cases.

`current` uses the checkout. For a staged trial set `PCL_CLIENT` to the absolute directory of its cost sources and `PCL_COMPILER` to the absolute path of the booter paired with its library. `STACK_KIB` sets the native stack limit for execution only. Avoid deep runs on recursive variants unless testing exhaustion. `GHC_STACK` separately controls the GHC runtime stack limit.

Each row runs in a fresh process on one source revision. The parent measures `launch_ns` around a subprocess including startup, loading, the repeated checks, reporting and exit. It excludes compilation and input generation. The executable size is the file size in bytes. Linux `VmHWM` reports peak resident KiB for that process, including the runtime. The inner timers exclude startup. CoD measures reading and indexing from just before preparing the revision until entry into the source callback. GHC measures reading the strict bytes and forcing the parser to weak head normal form separately. CoD reuses the index and grammar across repeated parses. The grammar column covers construction. Parse time includes result-region creation, diagnostics and parse-region release. Verified time also includes the tree walk and result release. Both are totals across repetitions. The observer samples the address of a local at calls from the generated object to the region reserve primitive during the first parse. The span is a lower bound. Request bytes exclude alignment and internal runtime allocations. G, P and N are used extents after grammar preparation, at parse release and before verification respectively. Capacity columns give mapped backing at those points. These include retained scratch, abandoned nodes and region metadata. They do not measure live AST bytes alone.

The Megaparsec column forces the matched observations on every call using one parser. Lazy preparation can occur during the first parse. The GHC peaks are live bytes observed during GC and maximum memory in use by the runtime. GHC allocation counts use RTS snapshots around the batch with a collection at each boundary. They include measurement overhead. Compare verified time, keeping the different preparation, stack and allocation boundaries visible. Use separate processes for repeated samples. A single run gives no stable speed ranking.

Use [the prebuilt cost reader](reader/README.md) to change the named branch, preserve the shared leaf or reject an ill-typed graph after the executable is built. The `reader` mode of `depth.sh` observes both row traversal and a prepared named branch.

See [the comparison and its limits](Evaluation.md) before using these observations to choose a parser.

## Borrowed outputs across synchronous callbacks

[check-loans.sh](check-loans.sh) checks declarations, emits providers and
runs these clients with a built booter. It uses the [operator fixtures](https://github.com/e-wrks/cod-effects/tree/6719bea3e825dd2bb7a8e1b1a197c7412997f915/papers/examples/grammar-authoring)
and the output-argument reader from [119ffe1](https://github.com/e-wrks/cod-seed/commit/119ffe142f6c3e6ca23aac79755741aadb05b420).
Run from the repository root with a sibling cod-effects checkout.

```sh
fixtures=$(mktemp -d)
git -C ../cod-effects archive 6719bea3e825dd2bb7a8e1b1a197c7412997f915 papers/examples/grammar-authoring | tar -x -C "$fixtures"
bash workloads/level-3/fixity-expressions/check-loans.sh build/checked/bin/cod-booter "$fixtures/papers/examples/grammar-authoring"
rm -r -- "$fixtures"
```

* CheckSpan reads the single byte and offers the span in P. Moving
  construction outside the supplier, then forcing backing growth before
  the offer, must keep the end at 1. A mutable reference initially gives
  the same result. Rebinding that slot to a second span in the supplier
  changes the end to 7 for both the next callback and the enclosing rule.
* The unchanged Depth caller, a local operator token and an inlined loop
  must each verify mixed precedence and recover into a valid declaration
  after missing a close at depths 1, 16 and 1,000. Check the whole marker
  sequence through the result read after parsing. The observer forces
  relocation on every resize and records it on stderr in this test.
  Depths 16 and 1,000 must each exercise movement. The counts cover the
  process and do not identify a particular owner.
* Compare the original rank output with a field output both inside and
  outside the continuation. Match the before and after fixtures and
  inspect the raw traces for a missing opener and overflow. On overflow
  the projected output stays 73, its preceding field stays 71 and its
  following field retains the right-associative direction.
