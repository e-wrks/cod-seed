# Authored infix operators

The numeric formula caller reads a vocabulary before parsing the formula file. Each vocabulary row gives associativity, rank, evaluation operation and spelling. The four baseline files register the same spellings with different fixities. The evaluator visits the grouped AST and applies `decimal` as `10*a+b` and `multiply` as `a*b`.

Unsigned ASCII decimal literals range from 0 through 18446744073709551615 inclusive at both owner widths. Leading zeros are valid. The CoD term uses `pcl.read_bounded_decimal`, and the reference checks its `Integer` conversion against the same bound before consuming trivia. This bound applies to literals. The evaluator has its own arithmetic behavior. [CoD numeric term](NumericTerms.cod) · [Megaparsec numeric term](Reference.hs#L131-L138)

The [Megaparsec reference](Reference.hs) uses 9.8.3 with `makeExprParser` from parser-combinators 1.3.0. Number and group terms are defined by the client. Symbolic tokens are complete contiguous runs in the client grammar’s alphabet. The CoD baseline recognizes ASCII. The reference also accepts the middle dot for the Unicode comparison below. Lookup compares the complete spelling, and each operator occurrence in the tree carries the original byte span. Exact `//` and `::` are excluded from the operator vocabulary. The numeric fixture has no fraction production. The longer spellings `//+` and `::+` are single tokens. [CoD v0.3.0 symbolic tokens](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Source.md#symbolic-tokens-and-operations)

With the pinned packages available to GHC, set `stage` to a writable directory for temporary files and run from the repository root.

```sh
workload="$PWD/workloads/level-3/authored-operators"
ghc -Wall -Werror -package megaparsec -package parser-combinators -package text \
    -outputdir "$stage/vocabulary-objects" -o "$stage/vocabulary" "$workload/Reference.hs"
for rules in left right nonassociative tight; do
    "$stage/vocabulary" "$workload/$rules.operators" "$workload/formulas.txt"
done
for input in decimal-limit decimal-overflow-tail missing-close; do
    "$stage/vocabulary" "$workload/left.operators" "$workload/$input.txt"
done
```

| Formula | Observation |
| --- | --- |
| `1 <+> 2 <+> 3` | `123` with left association, `33` with right association, or the second operator rejected at `[8,11)` with nonassociativity. The two occurrence spans are `[2,5)` and `[8,11)`. |
| `1 <+> 2 * 3` | `16` when `<+>` binds more loosely than `*`, `36` when it binds more tightly. |
| `1 <+> (2 <+> 3)` | `33` in all four vocabularies. The inner parentheses establish an independent expression. |
| `1 <+>> 2`, `1 //+ 2`, `1 ::+ 2`, `1 :: 2` | Complete unexpected tokens at `[44,48)`, `[53,56)`, `[61,64)` and `[69,71)`. Each expected set contains `<+>`, `*` and the label `end of formula`. |
| `1 <+> )` | The consumed operator requires a term. The diagnostic retains `)` at `[80,81)` and only the label `term`. |
| `4*5` | Recovery reaches the final formula at `[82,85)` and evaluates it to `20`. |

For the equal-rank cases, run the same reference against `same-rank.txt` with `equal-left`, `equal-right`, `equal-mixed` and `equal-nonassociative`. The first formula evaluates to `36` with two left-associative entries and to `16` with two right-associative entries. The flipped operator order gives different tree shapes with both evaluating to `23`. The mixed and nonassociative tables reject the first two formulas at `[8,9)` and `[18,21)`. All four tables accept the two explicitly grouped expressions and evaluate them to `36` and `16`. [Merged infix fixity contract](https://github.com/e-wrks/cod-lang/blob/02741f4ea352820651b8174368faf701acd7352d/spec/Source.md#user-defined-infix-fixity)

Run `tighter-mixed.operators` against `tighter-between.txt` to check the chain across the tighter `%` expression. The first two formulas reject at `*` `[12,13)` and `<+>` `[26,29)` in the two source orders. The explicitly grouped formulas produce `64` and `34`, with `%` still grouping before either rank-2 operator.

With the same vocabulary, `nested-conflict.txt` checks the group boundary. The first line reports the complete `<+>` at `[11,14)` and expects `%`, `*`, and `closing parenthesis`. The second line expects only `term` at `[25,26)`. Recovery reaches `4*5` at `[27,30)`. The Haskell boundary reports complete symbolic chunks at both the group and line terminators.

With `left.operators`, `nested-spans.txt` parses `((2)) * 3`. The outer and inner groups span `[0,5)` and `[1,4)`, and the `*` starts at byte 6 after the space. The complete expression evaluates to `6`.

`decimal-limit.txt` reports `decimal literal exceeds 18446744073709551615` at byte 20, then accepts `7` at `[21,22)`, the exact maximum, zero, and `0007`. `decimal-overflow-tail.txt` reports the same error at byte 22 after the entire digit run. Recovery starts at that LF and reaches `7` at `[23,24)`. [Limit fixture](decimal-limit.txt) · [Overflow-tail fixture](decimal-overflow-tail.txt)

`missing-close.txt` reports the LF at byte 8 and EOF at byte 13. Both errors expect `closing parenthesis`, `*` and `<+>`. The middle formula survives at `[9,10)` and evaluates to `3`. [Missing close fixture](missing-close.txt)

## UTF-8 operator comparison

The [client vocabulary](middle-dot.operators) gives `·` the decimal operation. The reference encodes U+00B7 with `Data.Text.Encoding.encodeUtf8` and compares the original bytes. Both vocabulary validation and expression parsing use the same maximal token rule. [Symbolic tokens in the merged specification](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/Source.md#symbolic-tokens-and-operations)

```sh
for input in middle-dot middle-dot-recovery; do
    "$stage/vocabulary" "$workload/middle-dot.operators" "$workload/$input.txt"
done
```

- [One operator](middle-dot.txt) gives `12` for `1 · 2`. The operator spans bytes `[2,4)` and the expression spans `[0,6)`.
- [Recovery](middle-dot-recovery.txt) rejects the whole unavailable `·+` at `[2,5)`, expecting `·` or the end of the formula. The next expression at `[8,14)` gives `12`.

[FormulaTokens.cod](FormulaTokens.cod) supplies the same scanner to vocabulary loading and formula parsing. It recognizes ASCII symbols directly and uses [read_rune](../../../booter/library/pcl/RuneInput.cod) to admit `"·":Rune`. A nonmember or malformed scalar remains available to the enclosing grammar. The two CoD cases above compare the original byte spans, the expected items and the evaluated tree after the parse region closes.

`read_rune(source, first, limit)` requires `first <= limit <= source.size`. It returns `AtEnd` for an empty range, `InvalidUtf8` for an invalid or incomplete first scalar, or `Decoded` with the Rune and the exclusive byte offset. The result contains no source loan. [CheckRuneRead.cod](CheckRuneRead.cod) exercises NUL, U+00B7, a four-byte rocket, cuts inside both multibyte scalars, a continuation byte, FF and invalid bounds. Run it with `--run CheckRuneRead.cod` and expect two lines containing `1`.

## Indexed CoD vocabulary

The independent CoD client loads each vocabulary, copies its spellings into the grammar region and validates its complete entry set before publishing the entry count. The client lexer supplies complete symbolic spans to `table.infix_at(source, first, past)`, which finds exact matches in the immutable table. [IndexedVocabulary.cod](IndexedVocabulary.cod) checks that the table works after the vocabulary file owner closes. It also checks that one available row for two declarations fails before publishing. The configured buffer sizes belong to the workload driver.

Run [CheckInfixLoan.cod](CheckInfixLoan.cod) without the archive. It prints `41` twice. The table and source use opposite owner widths. Each bound grows one backing after both loans have been selected. With the [movement observer](../fixity-expressions/README.md#cod-comparison), expect two movement reports before each answer. Lookup matches the two bytes of `·`, rejects `·+` as a whole and also works when both loans share one owner. [WrongInfixLoan.cod](WrongInfixLoan.cod) must reject a distinct byte-array type with the same layout.

Prepare the source driver with the [transfer manifest setup](../transfer-manifest/README.md) through `chmod +x "$stage/link"`. From the repository root run the following.

```sh
repo=$PWD
export PCL_WORKLOAD_CLANG="$repo/.deps/llvm/bin/clang"
cd workloads/level-3/authored-operators
CC="$stage/link" TMPDIR="$stage" "$repo/build/checked/bin/cod-booter" \
    --run IndexedVocabulary.cod "$stage/source-driver.a"
```

Expect six lines containing `1`. The four valid vocabularies check recognized operators, complete unavailable spellings and out-of-range spans at both owner widths. The last two checks reject a second declaration of the same spelling before publishing the vocabulary. [Duplicate vocabulary](duplicate.operators)

## Indexed CoD formulas

[NumericTerms.cod](NumericTerms.cod) uses `pcl.expression_line` with the indexed boundary, label, symbolic scanner and trivia. The builder uses `ExpressionDrafts[Formula]` and `build_terms` with the literal reader, Group constructor and binary constructor. It needs no argument-list actions. The library handles precedence, grouping and committed operand failure in a loop. Each binary constructor receives the original occurrence and runtime table row as well as the two readonly children. The result belongs to the caller. The independent open-exit control retains the ordinary recursive term, and evaluation of the completed numeric tree remains recursive. [Reference.hs](Reference.hs) supplies the same term categories and vocabulary to `makeExprParser`.

The numeric grammar supplies space and tab as trivia and disables line comments. Its vocabulary bounds every trivia scan by the current row. The expression lexer computes the operator's token span and trailing trivia boundary before selecting it. The parser commits the saved boundary and discards the preceding token's hint when it consumes the operator. [Vocabulary rows](Vocabulary.cod) · [Numeric expression](NumericTerms.cod)

The [hosted driver](IndexedFormulas.cod) checks the baseline and equal-rank vocabularies at both owner widths. It publishes each root after the line terminator accepts and checks the published trees after the parse region closes. It compares the complete unexpected spans and expected sets, including the closing-parenthesis conflict and the missing operand. It checks that rejected declarations leave the draft empty and recovery reaches the next valid indexed line.

The driver supplies a declaration grammar and diagnostic observer to `pcl.run_in`. The grammar composes `pcl.repeat_to_end` with `pcl.with_recovery`. The repetition follows the byte cursor through EOF. The formula grammar owns each declaration, its line recovery and its publication. A blank line reaches the grammar, and an empty file runs no item. The EOF fixture leaves the first root published. Recovery consumes the blank line's LF at byte 2, producing a consumed success at byte 3 with no hint. The unfinished right operand at EOF produces an empty recovery success at byte 8 with `term` still expected. Both original errors are registered. [CoD driver](IndexedFormulas.cod) · [Megaparsec production](Reference.hs#L148-L152)

With the source driver prepared as above, run the following from `workloads/level-3/authored-operators`.

```sh
CC="$stage/link" TMPDIR="$stage" "$repo/build/checked/bin/cod-booter" \
    --run IndexedFormulas.cod "$stage/source-driver.a"
```

Expect 36 lines containing `1`. A failed vocabulary load prints `8`. The full numeric client also passes `--check-declarations`. The cost grammar uses the shared expression and grouping operations to build its own expression type. [Cost grammar comparison](../fixity-expressions/README.md#cod-comparison)

Run `--check-declarations CheckPublicExit.cod` and `--run CheckPublicExit.cod` with the same booter. The open branch of `pcl.infix_phrase` exposes the caller's exit just as `pcl.infix_expression` does. The test supplies the real LF position 11. Only the completion choice can select private line handling. On `1 <+> 2 * 3`, the inner binary supplier sees an empty expected set and the outer supplier saves a head containing only `*`. The final exit contains both `<+>` and `*`. Both heads remain readable after consuming LF and releasing the vocabulary. The check prints `1` at each owner width and needs no source-driver archive. [Public exit check](CheckPublicExit.cod)

Run [CheckRecoveryHints.cod](CheckRecoveryHints.cod) with the same booter. It prints `1` at each owner width and needs no source-driver archive. The checks cover successful recovery's consumption class, eligible original hints, discarded supplier hints, and restoration of diagnostic and publication state after a failed recovery.

Run `CheckBoundedDecimal.cod` with the same booter. It needs no source-driver archive and prints `1` at both widths. It checks a caller-selected bound, the unchanged result on failure, the cursor before a delimiter, and a zero bound. [Public decimal reader check](CheckBoundedDecimal.cod)

Run `--check-declarations CheckRepeatToEnd.cod` and `--run CheckRepeatToEnd.cod` with the same booter. The [repetition check](CheckRepeatToEnd.cod) prints `1` at each owner width. Both operations reject a nonadvancing item.

- `repeat_to_end` calls no item on empty input and consumes `ab` in two one-byte steps. An unrecovered empty failure before EOF fails the repetition and preserves the original error. A general `many` can stop successfully there.
- `repeat_until` tries the closer first. An EOF closer runs once on empty input and three times on `ab`. A consumed closer failure skips the item. If the second closer raises an exception, the caller catches it at byte 1 and runs cleanup once.

[CheckExpressionBoundary.cod](CheckExpressionBoundary.cod) checks the writable exit loan independently of the generic parser. It receives the exit from `pcl.expression_exit` and passes it to `pcl.expression_end` alongside a source in another owner. Check it with `--check-declarations` and then `--run`. The run prints `1` at each owner width.

## Typed binary construction checkpoint

[CheckTypedConstruction.cod](CheckTypedConstruction.cod) exercises one imported generic `here` supplier with a client-defined result and two separate owners. A procedure forwards loans to the children and result from its caller and supplies its own run region. The callback reads the children through readonly loans, takes the occurrence span from the run owner, and writes the combined value and span into the result owner. The caller reads that result after the run closes. [CoD v0.3.0 direct lexical access](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Calls.md#direct-lexical-access)

```sh
./build.sh
build/bin/cod-booter --check-declarations workloads/level-3/authored-operators/CheckTypedConstruction.cod
build/bin/cod-booter --run workloads/level-3/authored-operators/CheckTypedConstruction.cod
```

The hosted command prints `2325` twice. The decimal combination `23` comes from the two children, and `25` records the operator span `[2,5)`. The two runs use 32-bit and 64-bit owner widths.

## Typed term and binary suppliers

[CheckTypedSuppliers.cod](CheckTypedSuppliers.cod) selects an imported generic operation and passes a term supplier and a binary supplier as positional arguments. The operation calls the term supplier twice with the same run and different result places, then combines the two terms. The caller reads `2325` at both widths after the run closes. The separate nested call with identical supplier signatures prints `12321` at each width. It checks that the outer and inner calls invoke the correct lexical suppliers and their captured digits.

[RelaySuppliers.cod](RelaySuppliers.cod) forwards its two suppliers in reverse order to another imported generic operation. The same driver observes `212` at both widths.

```sh
build/bin/cod-booter --check-declarations workloads/level-3/authored-operators/CheckTypedSuppliers.cod
build/bin/cod-booter --run workloads/level-3/authored-operators/CheckTypedSuppliers.cod
```

## Recursive supplier calls

[CheckRecursiveSuppliers.cod](CheckRecursiveSuppliers.cod) checks an imported generic operation that forwards the two suppliers through a direct recursive call. The saved left value and the completed right value give `2325` at both widths after the run region closes. The supplied missing-term control gives `200`, with the left term set to `2` and the right term and combined result still `0`. A second case swaps the two suppliers and their owners at the recursive call. It prints `2` with owner widths 32/64 and 64/32. The right owner reaches the first formal of the next activation even though the function only invokes its first supplier directly.

```sh
build/bin/cod-booter --check-declarations workloads/level-3/authored-operators/CheckRecursiveSuppliers.cod
build/bin/cod-booter --run workloads/level-3/authored-operators/CheckRecursiveSuppliers.cod
```

[CheckGuardedSuppliers.cod](CheckGuardedSuppliers.cod) checks an imported generic parser that calls a private helper with writable access to its run state. The helper stops or allows a second supplier call. A second case offers two independent span offsets between a readonly child and a writable result. Check the client with `--check-declarations` and then `--run`. The run prints `1 1 2 2 214 214` on separate lines.

## Expression draft

[CheckExpressionDraft.cod](CheckExpressionDraft.cod) selects `ResultSlot` through `using "pcl"`. It binds the first node, holds a readonly loan through a 1 MiB allocation in the same region, then rebinds the slot to the second node and reads both values. Finally it clears the slot. Expect `1231` at both owner widths. The outer digits record an initially empty draft and a successfully cleared draft.

[DraftOperands.cod](DraftOperands.cod) offers two readonly nodes and the writable typed draft to the caller's supplier. The supplier allocates its completed node in the slot's owner and installs it in the draft. The additional output is `23` at both widths.

The span check offers a writable occurrence in the parse region to an imported scanner, then gives a readonly loan of that occurrence and the draft to the client's node constructor. The output node retains the span `2`–`5` after the parse region closes and prints `25` at both widths.

```sh
build/bin/cod-booter --check-declarations workloads/level-3/authored-operators/CheckExpressionDraft.cod
build/bin/cod-booter --run workloads/level-3/authored-operators/CheckExpressionDraft.cod
```

## Prepared lookup experiment

This revision compares lookup by complete spelling with a first-byte index. Keep the accepted vocabulary frozen for both views. Rebuild the index for each vocabulary. Run `dispatch.sh` after building the matching library and compiler. Each timed batch makes 200000 lookups of already delimited spans, four per iteration. The check weights the rows of `<+>`, `<+>>`, the unknown `<+>>>` and `*` by 1, 10, 100 and 1000. The miss returns the row count. The second and third vocabularies reverse the original rows and add 29 before them. All these extra spellings share the first byte with the two probes only in the last vocabulary. The input and executable are unchanged.

Preparation is measured after shared loading and validation. Relative to the empty route array the index adds 8 × (256 + count) bytes. Compare the median of each pair of times in linear, indexed, indexed, linear order across the five processes. For end-to-end observations the same IndexedFormulas executable checks both views, including unknown tokens, expected sets and changed ranks. IndexedCosts uses the prepared table with its original single-byte scanner. This is a separate trial. It does not select an automatic size threshold.
