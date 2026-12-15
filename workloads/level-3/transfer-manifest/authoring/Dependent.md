# Feeding a parsed value to the next rule

The [two manifest productions](../InlineFrame.cod) now bind the accepted
number as `size` in the rule that uses it. The same
[decimal_then](../../../../booter/library/pcl/ByteStream.cod#L287-L302)
also feeds [operator declarations](../../operator-declarations/Reader.cod#L189-L203).
The change removes two manifest adapters and an explicit operator rank slot.
It still takes more work to compose these rules than with Megaparsec 9.8.3.
In particular, the author has to know whether the next parser starts fresh
or continues an earlier result.

## The actual edit

Apply [limits.diff](limits.diff) to [16e6c8e](https://github.com/e-wrks/cod-seed/tree/16e6c8e/workloads/level-3/transfer-manifest)
to get the corrected two-limit grammar in both languages. The Haskell
`counted` helper binds an action's result once for both productions.

```haskell
counted number separator item = do
    size <- number
    separator
    spanned $ Bytes.pack . map (toEnum . fromIntegral) <$> count size (label item (satisfy (ascii (/= '\n'))))
```

For a note, the caller supplies `limitedDecimal 3 "note length" "note exceeds 3 bytes"`,
`void (byte ':')` and `"note byte"`. For an inline frame it supplies
`payloadLength`, `close` and `"payload byte"`. The number lexeme consumes
horizontal trivia after its digits. Both callers bind the returned span
and bytes as `payload`.

The original CoD `counted_line_bytes` combined the number, a supplied
separator and the byte read. It owned the count slot. The new note passes
the count directly to a rule in the receiving body.

```cod
    if (!decimal_then(run, source, issue, 3:UInt64, "note length", "note exceeds 3 bytes", true -> hint) (size) => {
        take_manifest_space(source, run);
        continue_with(() => {{ expect_chunk(run, source, issue, ":"):void }}, run, issue):void;
        line_bytes_after(run, source, lines, issue, result.payload, size, "note byte"):void
    }) return false;
```

The frame supplies `rule.maximum` and its own labels. It calls
`separator(source, run, issue)` before the same indexed read. Only the
head through `[` and its infallible trivia is attempted. A missing bracket
leaves the alias available. The enclosing [declaration](../Manifest.cod)
still decides when the draft becomes visible. The added note is enabled
by the paired edit in [check.sh](check.sh). The main manifest keeps its
three original choices.

The operator reader disables the digit continuation hint. It parses the
spelling first and writes the accepted rank to the draft only on success.
It needs no separator protocol or byte index. Replacing the inferred
receiver `(rank)` with `(rank:bool)` is rejected at the supplier. The
rank is an independent UInt64. Handoff to a synchronous `here` keeps the
source, session and output in their original owners. See CoD v0.4.0
[Parser](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md)
and [Generator and loop body](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Iteration.md#generator-and-loop-body).

## What authors still pay

Physical lines include the whole declaration from its signature through
its closing brace. File totals also include imports, data, comments and
blank lines. These counts locate work. They do not measure productivity.

| Site | Two limits at 16e6c8e | Current |
| --- | ---: | ---: |
| Note including its adapter | 10 + 8 | 14 |
| Frame including its adapter | 10 + 6 | 13 |
| Shared head and bracket separator | 5 + 9 | 7 + 9 |
| Whole InlineFrame module | 66 | 59 |
| ManifestTokens | 60 | 49 |
| Operator reader before the inheritance edit | 442 | 439 |

The two adapters each took five or six arguments and three owner roles.
The removed `length_then` in ManifestTokens was already unused by the
corrected comparison. Its 11 lines are separate cleanup. In the procedure
bodies of InlineFrame, occurrences of `run/source/lines/issue` change from
28/16/4/19 to 26/16/2/17, including four cursor reads in each version.
Both public productions still name S for the revision, P for session and
diagnostic, N for result storage and, for the frame, G for configuration.
Each repeats the decimal and indexed-read arguments and writes both ends
of the declaration. A change to the digit policy can now be local to the
production. A different result type still needs its own typed handoff.

In the patched Reference.hs, `note` and `inlineFrame` each occupy seven
lines including their signatures. They share five lines for `counted`,
five for `limitedDecimal` and two for `payloadLength`. The complete
357-line file includes the other grammar rules and the runner. The
Haskell parser carries its state through composition and can substitute
any `Parser Int` at the number position.

One-time public CoD changes since 16e6c8e are +30/−5 lines in ByteStream,
+7 in Choice and +6/−2 in the public exports. The numeric temporary and
two calls to `continue_with` live inside `decimal_then`. The library
keeps `counted_line_bytes` for existing callers and shares the guarded
line lookup with them. [Edits.cod](Edits.cod) is 144 lines of existing
driver work. The additional [observer](Observe.cod) and [formatter](probe.py)
cost 135 and 23 lines, alongside the 51-line [Haskell probe](https://github.com/e-wrks/cod-effects/blob/30faf9b25b9efaac6a04a83b9b598708a0956e6f/papers/examples/dependent-rules/Probe.hs).
None of these observers is required in a production.

## Failure and choice

- Both public rules continue a previous success. [CheckDependent](../CheckDependent.cod)
  first fails to match `[` on input `4`. The valid digit must remain unread.
  Neither the receiver nor the indexed read runs, even with no line row.
  The earlier expectation survives. A callback assertion skips the pending
  assignment and runs cleanup in the enclosing full scope once.
- In a fresh right arm after trying the limit 3 on `4`, the previous
  outcome is also empty failure. Begin that arm with `succeed(run)`
  before continuing with the limit 4. This accepts at 1 with EOF. The
  existing `match_chunk(run, source, "")` works too. Omitting both stops
  at 0. The author still marks this distinction. A successful head such
  as the manifest keyword already establishes the sequence.
- [CheckDecimalHint](../CheckDecimalHint.cod) offers 12 once even when a
  consumer attempt rewinds to 2 and leaves an error at 3. The digit and
  consumer expectations both survive. [Trivia](trivia.expected) checks
  the adjacent error at 32 against the colon alone at 43 after a gap.
- The [15 observations](https://github.com/e-wrks/cod-effects/blob/30faf9b25b9efaac6a04a83b9b598708a0956e6f/papers/examples/dependent-rules/probe.expected)
  include deliberately different scopes. Ending the attempt before the
  bracket commits at 15 on an alias. Through the bracket it falls back
  at 0 and the statement accepts at 23. Trying the entire frame hides
  failures at 11 and 13. A trailing byte at 10 leaves the rule successful
  but prevents statement publication. The observer reads accepted
  payloads after closing P, including the empty interval, a leading space
  and all three UTF-8 bytes of 界. The source is still live. Failure
  leaves the previous payload end at 17.

## Alternatives retained for review

[First supplier](trials/first.diff) gives the body before the policy.
It takes 60 lines for InlineFrame plus [20 local lines](trials/Rules.cod).
The selected trailing form keeps the decimal policy before its use and
guards the index lookup after a failed separator.

[Scoped exit](trials/exits.diff) gives a direct `val size <- decimal_after(...)`
at the cost of 61 lines for InlineFrame and [31 helper lines](trials/Exits.cod).
It needs an installation at each relevant boundary.
[Boundary](trials/Boundary.cod) tries a digit then a literal `x`. A local
installation lets the fallback consume `x` at 1. Without it the outer
installation returns 99 and skips the choice. Both manifest variants
matched the 15 observations, so those alone cannot distinguish the designs.
The [explicit bottom-returning supplier](trials/Direct.cod) stops at 7:25
on the checked booter with an unsupported first `here` parameter.

[The second result type](trials/span.diff) supplies a readonly ByteSpan
to the name or call decision. It saves two lines in `named`, adds one
import and [12 lines](trials/Spanned.cod) of private code, and allocates
a span in P for each successful name. Both operator edits passed. The
public reader keeps its local span. Passing two independent offsets
instead avoids the P allocation but drops the named span at the handoff.

In [CheckSpan](trials/CheckSpan.cod) the one-byte input `x` gives 1.
Removing `in P` from the offer and construction fails at `next(span)`
on the checked booter. Moving the P construction outside the nested
supplier passed declarations but crashed during hosting at ccda243.
The [capture checks](../../fixity-expressions/check-loans.sh) now require
both placements to give 1, including after a forced move. The historical
comparison used an independent decimal value. To try the captured span
in a private copy
with the built checkout as the working directory, run the following
commands with core dumps disabled.

```sh
ulimit -c 0
t=workloads/level-3/transfer-manifest/authoring/trials
copy=$(mktemp -d)
cp "$t/CheckSpan.cod" "$t/Spanned.cod" "$copy/"
patch -s -p1 --fuzz=0 -d "$copy" < "$t/capture.diff"
build/checked/bin/cod-booter --check-declarations "$copy/CheckSpan.cod"
build/checked/bin/cod-booter --run "$copy/CheckSpan.cod"
```

## Repeating the comparison

Use the checked booter, GHC with Megaparsec 9.8.3, Python 3 and GNU
patch. Set `examples` to `papers/examples` from a Git archive of
[cod-effects at 30faf9b](https://github.com/e-wrks/cod-effects/tree/30faf9b25b9efaac6a04a83b9b598708a0956e6f/papers/examples).
Run from the cod-seed root with a private scratch directory in `TMPDIR`.

```sh
m=workloads/level-3/transfer-manifest
bash "$m/authoring/check.sh" "$examples/dependent-rules"
bash "$m/authoring/trials/check.sh" "$examples"
bash workloads/level-3/operator-declarations/check.sh "$examples/grammar-authoring"
for driver in CheckDependent CheckDecimalHint; do
    build/checked/bin/cod-booter --check-declarations "$m/$driver.cod"
    build/checked/bin/cod-booter --run "$m/$driver.cod"
done
```

The first command checks the original local implementation, the public
counted rule and the new lexical productions. Each has 15 observations,
then 15, 21 and 21 declarations with eight extra trivia cases per edit.
The second checks the alternatives above. The third checks 34 statements
before and after the operator edit plus ten tie cases per CoD reader.
The final two controls give 41 and 1/1. See the [manifest driver](../README.md)
for the 20 integrated results and the one-byte repetition control.
These comparisons measure observable behavior and author work. They
do not establish an optimized performance result.
