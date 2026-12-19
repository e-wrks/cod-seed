# Transfer manifest parser comparison

> **Current private replay.** Run IndexedManifest under the private stage. Its fourth marker is 526. The name bytes after the matched keywords fail at 5 and 26. Failed recovery retains the deeper frame error and the entry expectation for route. See [the staged library and comparison](../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/transfer-manifest).

A manifest declares inline byte frames, aliases for previously named frames, and routes to named frames. For `frame notice [5]:a;b=c`, the count selects the five bytes following the colon. A frame can have zero bytes, and a multibyte UTF-8 character contributes its encoded byte count. A payload ends before the line feed. An alias uses `frame dispatch = notice`. A route uses `route daily -> dispatch`. Name resolution belongs to the layer that interprets the parsed declarations.

The inline and alias forms share the `frame` keyword and name. A failed inline declaration now retries the alias from entry. After `[`, an invalid length or a short payload gives the farthest diagnostic, even after the alias and route rules have run. Recovery skips the rest of that line and retains the original error. An unrecognized declaration leaves the expected keyword set from the two alternatives. The comparison uses half-open spans in bytes, including for the UTF-8 payload. [Parser routing contract](https://github.com/e-wrks/cod-lang/blob/3bf4aef3dcd47259a678b0cbe39628c4a0f9752a/design/ParserCombinatorLibSupport.md#how-the-combinators-route-control)

Run the independent Megaparsec 9.8.3 reference with `cabal run ./Reference.hs -- valid.manifest recover.manifest oversize.manifest boundary.manifest`. It produces five declarations for the valid manifest. The recovered manifest reports errors at byte offsets 14, 39, 54 and 55 and produces the route spanning `[75,95)`. The oversized count produces the custom error `payload length exceeds 65535 bytes` at byte 22 and preserves the later route. The boundary case rejects two declarations with keyword prefixes followed by identifier bytes and accepts a route ending at EOF. Pass `--lookahead valid.manifest` to preview the alias across the first LF and then replay the inline frame from offset zero. Pass `--backtrack valid.manifest` to report an error at byte 47 after two declarations and replay from offset zero.

Run `cabal run ./Reference.hs -- --bundle recover.manifest` to register the recovered errors with Megaparsec. The runner reports `failed` followed by the four structured errors in byte order. With `--bundle valid.manifest` it reports `clean`. The regular output also shows the declarations reached after recovery.

The CoD grammar uses the same files. The source driver gives it one readonly revision with the original bytes and line index. The hosted check builds the grammar, run and result in separate in-memory regions at each owner width. It checks the five declarations, previews the alias across LF and replays the first declaration, and reads the retained AST spans after the run closes. A failed end-of-input check after two declarations reports byte 47 and rewinds to byte zero. Recovery of that rewound failure starts at byte zero and reaches byte 23 while preserving the byte-47 diagnostic. The malformed inputs check unexpected bytes, labels, both keyword expectations at byte 55 and the custom oversize message. A failed recovery attempt keeps the original diagnostic. Each recovered manifest reaches its final route.

The lookahead and rewind checks start with `empty` published at `[47,63)`. They use separate probe destinations, so the preview delivers the alias at `[23,46)` while the published frame, cursor and publication count are preserved. The rewind check wraps its attempt in `pcl.observing`, verifies the published frame before replay, then parses the inline frame at `[0,22)` and replaces the working issue. The saved diagnostic still points to `f` at `[47,48)` and expects `end of manifest`. The snapshot belongs to the live run, and resolving its byte span uses the same input revision. [CoD rewind check](IndexedManifest.cod) · [Megaparsec rewind and failed recovery](Reference.hs#L131-L152)

The manifest supplies a declaration with recovery to `pcl.repeat_to_end`. The shared operation owns EOF and advances by the cursor. The grammar owns where recovery resumes and what a completed declaration publishes. The final route in the boundary fixture ends at EOF without LF. [CoD driver](IndexedManifest.cod) · [Megaparsec production](Reference.hs#L116-L120)

The ordinary declaration parser uses `pcl.with_line_recovery` to skip the line at the cursor and register the original diagnostic once. An attempted parse can rewind the cursor without moving the reported error. In [the rewind check](IndexedManifest.cod), recovery starts at byte 0 and resumes at byte 23. The diagnostic still points at byte 47. The next declaration is the alias at `[23,46)`.

The driver opens a fresh run region with `fresh_run` and supplies the grammar and completion observer to `run_in`. The observer calls `bundle.visit()` to check and render the ordered diagnostics against the indexed source. The recovered manifest reaches EOF with a successful grammar exit and four errors in its report. A clean run has an empty bundle. The result region still holds the completed route after the run region closes.

`pcl.with_recovery` supplies a readonly reference to the original diagnostic when the parser fails. Update a former `() => {{ ... }}` recovery handler to `(original) => {{ ... }}`. Use `original` to inspect or register the error after a recovery parser reuses the working diagnostic. In [oversize.manifest](oversize.manifest), the route probe expects `route` on `[22,27)`. The handler still registers `payload length exceeds 65535 bytes` at byte 22, skips the invalid line and preserves the recovered route at `[32,52)`. Run `cabal run ./Reference.hs -- --recovery-diagnostic oversize.manifest` for the same probe, error report and route in Megaparsec. [CoD recovery probe](IndexedManifest.cod) · [Recovery rules](https://github.com/e-wrks/cod-lang/blob/4853d582f7c89c488d4cea065dbfb95de9fbb6fd/design/ParserCombinatorLibSupport.md#how-the-combinators-route-control)

The counted-payload case runs the same grammar again from inside the outer grammar supplier after recovery reaches byte 55. Both calls share the readonly grammar and indexed source. Each gets its own run and result region, with 32-bit outer and 64-bit inner owners and then the reverse. Once the inner run closes, its result still holds the route at [74,94) and the CR payload at [108,109). After releasing that result and before the outer parser advances, the outer run still has two publications, one registered `payload byte` error at LF 54, the working issue at that same LF, the completed frame at [17,35) with name `first` at [23,28) and payload `xy` at [33,35), and an empty route. The outer result remains readable after the outer run closes and after a fresh sequential parse.

Each declaration prepares its spans in local storage. Once trailing trivia and LF or EOF are accepted, the selected declaration replaces the last accepted result of its kind. In [publication.manifest](publication.manifest), `choose_frame` parses `frame other [1]:z` as a prefix through byte 36. The complete declaration fails on `j` at [37,38) with `end of declaration` expected. Recovery preserves the previous frame `first` at [0,18), including its name and `xy` payload. That frame and the EOF-terminated route [42,62) remain readable after the run closes. The Megaparsec reference returns the same two declarations and error.

For example, `route <- route_draft` writes all three spans through the existing writable route loan. The `const ref` draft binding fixes the source, and `const owner N` is sufficient to update the caller’s target. The records contain only byte offsets. Resolving a spelling still requires the same indexed revision. [CoD v0.3.0 payload transfer](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Storage.md#payload-transfer-and-place-selection)

Run [CheckPublication.cod](CheckPublication.cod) with `--run` to read the destination through a loan taken before publication. It returns `62` at each owner width after the draft’s last offset changes to zero. [WrongPublication.cod](WrongPublication.cod) attempts to write a FrameReference into a Route with identical fields. [ReadonlyPublication.cod](ReadonlyPublication.cod) attempts to write through a readonly loan. Both should fail at the assignment.

A second inner run tests a failure during delivery. The supplied observer visits both diagnostics and validates the completed result. Within that callback it allocates a local two-element array and uses the observed offset 73 to index it. A catch outside the inner run and result scopes handles the bounds error and checks the same outer checkpoint before parsing resumes. The failing observer enters once and its normal continuation is skipped. The outer observer still enters once and sees its own two diagnostics. A separate run lets the failure escape the outer grammar and checks that the outer observer is skipped. Its discarded result has a full `{{ ... }}` scope inside the protected body so the result closes before the surrounding catch.

Run `cabal run ./Reference.hs -- --nested count.manifest` for the independent Megaparsec comparison. It reports the outer cursor and registered offsets as `(55,[54])` before and after the inner invocation. Both completed parses produce the same entries and a report with offsets 54 and 73. The CoD case additionally checks the reads and releases of the two result owners. [Nested CoD check](IndexedManifest.cod#L573) · [Megaparsec driver](Reference.hs#L134)

[CheckRunCompletion.cod](CheckRunCompletion.cod) checks a normal terminal failure, a subsequent clean run, and departures from the grammar and the completion observer. It prints `2`, `1`, `3` and `4` at each width. The public runner calls the observer once after a normal grammar exit, and a grammar departure skips the observer.

The observer keeps a fixed readonly reference to the offered bundle.
On terminal failure it grows the run region through the working diagnostic
and reads offsets 1 and 2 through that reference. To force a move on Linux,
use the [movement wrapper](../fixity-expressions/README.md#cod-comparison)
with this client and omit the source-driver archive. Expect one
`result region moved` line before each `2`. Here the moved region holds
the parser run.

[CheckDiagnosticHistory.cod](CheckDiagnosticHistory.cod) selects `ParseSession` and `DiagnosticBundle` from `pcl/DiagnosticBundles.cod` and calls `session.finish_diagnostics(issue)` directly. It exercises registration from two working diagnostics, rollback on failed attempts and successful lookahead, choice and failed recovery, and terminal-first ordering at equal offsets. Check it with `--check-declarations` and `--run`. It prints eight lines containing `1`, four observations at each owner width.

[CheckObserving.cod](CheckObserving.cod) prints `111111` at each width. It checks null on success, preservation of success hints, conversion of both failure classes, same-position failure hints, preservation of a registration, and survival of a snapshot across run backing growth. It needs no source-driver archive.

The `frame` and `route` productions pass their identifier-continuation predicate to `pcl.match_keyword`. The keyword failure leaves entry available for declaration choice, which keeps the alternate entry diagnostics at bytes 0 and 21 in the boundary fixture. [CoD keyword](ManifestTokens.cod) · [Megaparsec keyword](Reference.hs#L68-L72)

Identifiers use `pcl.take_byte_run` to capture the spelling before the grammar skips trivia. In the tabbed route the name spans `[8,12)` and the destination spans `[17,22)`. That route remains published after `route name` fails on `9` at byte 31. Recovery then accepts the EOF-terminated route at `[42,62)`. [CoD token rule](ManifestTokens.cod) · [Tabbed route](token-spans.manifest)

At the start of a declaration, use `pcl.take_line_trivia` before the **whole** choice. An indented route still gets its turn after a frame mismatch. Once the choice fails, the indentation commits the declaration. The scan leaves LF available and reports empty success if it consumes nothing. After a token, use `pcl.skip_line_trivia` to keep the token’s outcome. Either operation expires earlier hints when it advances.

Run `cabal run ./Reference.hs -- --indentation leading.manifest` for the outer choice. On [the first line](leading.manifest), a fallback matches `wrong` and ends at byte 5. On the second line a tab and space precede the same word. The parser stops at 13 expecting `frame` or `route` and skips that fallback. Run without `--indentation` to see both diagnostics and recovery to the empty frame at `[26,39)` and the route at `[41,57)`.

The [manifest grammar](Manifest.cod) ends a declaration with a labelled choice of LF or EOF. A trailing space or LF after `frame ok [0]:` puts the cursor at 14. Both inputs publish the same frame at `[0,13)` with an empty payload at `[13,13)`. To observe what the next parser inherits, require `!` immediately afterwards.

| Reference command | Expected at byte 14 |
| --- | --- |
| `cabal run ./Reference.hs -- --line-end end-space.manifest` | `!` and the label `end of declaration` |
| `cabal run ./Reference.hs -- --line-end end-lf.manifest` | `!` only |

In the [space case](end-space.manifest), EOF succeeds without consuming input, so the failed LF match contributes a hint that the label renames. In the [LF case](end-lf.manifest), the first alternative consumes the newline. A failure of the following parser leaves the accepted frame visible. A failure *inside* the line boundary, such as the junk at byte 37 in [the publication case](publication.manifest), leaves the previous frame visible.

Use `pcl.continue_with` immediately after a parser or a combined prefix has returned on the same session and working diagnostic. It skips the next step on failure and calls it once on success. Its Boolean result says whether the combined parse succeeded. The session keeps the empty or consumed classification. Use `sequence_with_diagnostics` when supplying both steps together. Both forms combine earlier hints with the next step's empty result before applying the prefix's commitment.

Use `pcl.reject_token(run, source, issue, count, kind, spelling)` when a grammar rule rejects the current token. The manifest uses it for the required gap, the alias separator and the route arrow. It reports up to `count` unexpected bytes, or EOF at the end, and returns an empty failure without advancing. The enclosing `continue_with` commits that failure after a consumed prefix. Use `issue.expected_failure(source, offset, count, kind, spelling)` to construct a diagnostic separately from a parser outcome. [Manifest rules](ManifestTokens.cod) · [Byte parsers](../../../booter/library/pcl/ByteStream.cod)

The [frame production](InlineFrame.cod) attempts the name and opening bracket together. A missing bracket permits the [alias](FrameReference.cod). Once the bracket matches, the next step reads the length. The [route](Route.cod) continues after the keyword and name, then after the arrow. Each production can return at the first failed step. [Horizontal trivia](ManifestTokens.cod) keeps the previous outcome and discards the previous hint only if it advances. The raw payload starts immediately after the colon.

Run `cabal run ./Reference.hs -- sequence.manifest` for the [four malformed heads](sequence.manifest). Expect `frame name` at 5, both `[` and `=` at 21, `->` on the two bytes `-x` at 31, and `destination frame` at 47. The driver checks commitment before line recovery. After the run closes, the alias at [50,68), the empty payload at [84,84) and the final route at [85,104) remain available.

Run `cabal run ./Reference.hs -- --continuations` for two ways to reach byte 2 of `12xy`. After the length, an attempted step rewinds and the combined failure stays committed. The diagnostic is at 3 and expects both `]` and `payload length`. An empty recovery at byte 2 lets the following empty failure take the fallback at 0. [CheckDecimalHint.cod](CheckDecimalHint.cod) checks both classifications directly, including the skipped steps and an exception from the next step. The choice probe first accepts empty input, then expects `2` at byte 0. The untried `1` branch would permit the sequence to succeed. CoD counts zero entries into that branch, and the reference takes the outer fallback.

Megaparsec binds the accepted length with `size <- payloadLength`. The CoD manifest's `decimal_then(..., true -> hint) (size) => { ... }` offers the accepted count before the separator consumes any horizontal trivia. A missing or overflowing length skips the callback. The receiving production uses that count through the closing bracket, colon and raw payload. In `[12x]`, the unexpected `x` is reported with both `closing payload bracket` and `payload length` expected. In `[12 x]`, the space consumes input and drops the length expectation. After a successful bracket, the missing colon in `[2]x` expects only `:`. All three files recover to a route on the next line. [CoD decimal and byte rules](../../../booter/library/pcl/ByteStream.cod#L287) · [CoD payload](InlineFrame.cod) · [Megaparsec payload](Reference.hs#L74-L88) · [Adjacent input](length-adjacent.manifest) · [Spaced input](length-spaced.manifest) · [Colon input](colon-after-length.manifest)

[Payload policies](payload-policies.manifest) compares two ways to admit a frame length after the shared head. Both reject `1048577` at byte 19. Ordered choice retains both custom messages in either branch order, and the renderer displays each on its own line in byte order. Wrapping both policies in `attempt` restores the cursor to 12 while retaining the diagnostic at 19. Repeating one policy yields one message. The stream policy accepts `65536` after batch rejection. Recovery registers the combined diagnostic once and keeps the route at `[29,47)` readable after the run closes. Run `cabal run ./Reference.hs -- --payload-policies payload-policies.manifest` for the independent comparison. [CoD policy check](CheckPayloadPolicies.cod)

[CheckDecimalHint.cod](CheckDecimalHint.cod) checks hint restoration after lookahead, retention through empty success and preservation in a formed failure after attempt. The actual `decimal_then` offers 12 once, then a consumer attempt rewinds to byte 2 while its error remains at byte 3 and expects both `]` and `payload length`. The check also observes one delivery of zero and no delivery for a missing or overflowing length. It prints `1` at each owner width.

[CheckScalarHere.cod](CheckScalarHere.cod) checks the imported callbacks that can pass a parsed length by value. The first callback returns a `UInt64` and the second receives it once. The check prints `1` for zero and the maximum `UInt64`, including a failing callback that skips delivery. Run it with `--check-declarations` and `--run` at each `--ptr-bits` setting.

The length supplies the count to `pcl.take_bounded_bytes`. The caller supplies the exclusive end of the admissible bytes, which is this line's LF or EOF. The operation publishes a span into the original source revision on success. Zero bytes yield an empty span. A short read advances through the available bytes and reports the boundary with the caller's label. A limit outside the revision or before the cursor raises `AssertionFailedError`. The [counted input](count.manifest) includes a CRLF line. CR at `[108,109)` belongs to its payload while LF ends the declaration. [CoD payload](InlineFrame.cod) · [Megaparsec payload](Reference.hs#L81-L88) · [CoD v0.3.0 built-in exceptions](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/BuiltinModules.md#standard-exceptions-and-output)

[CheckCountedBytes.cod](CheckCountedBytes.cod) prints `1` at both widths. It checks exact fit, zero at LF and EOF, empty and consuming shortages, an outsize count, and invalid bounds. The span remains readable with its original offsets after a failed call.

Run the hosted check after `./build.sh selfcheck`. Set `stage` to an absolute writable directory for temporary files, then run these commands from the repository root. The archive uses the booter's existing source driver.

```sh
repo=$PWD
export PCL_WORKLOAD_CLANG="$repo/.deps/llvm/bin/clang"
mkdir -p "$stage"
for component in path source source_use; do
    "$PCL_WORKLOAD_CLANG" -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        -c "booter/native/${component}_provider.c" -o "$stage/$component.o"
done
"$repo/.deps/llvm/bin/llvm-ar" rcs "$stage/source-driver.a" \
    "$stage/path.o" "$stage/source.o" "$stage/source_use.o"
cat >"$stage/link" <<'SH'
#!/bin/sh
exec "$PCL_WORKLOAD_CLANG" -ffunction-sections -fdata-sections -Wl,--gc-sections "$@"
SH
chmod +x "$stage/link"
bash workloads/level-3/parser-backtracking/stage.sh "$stage"
cd workloads/level-3/transfer-manifest
CC="$stage/link" TMPDIR="$stage" "$stage/bin/cod-booter" \
    --run IndexedManifest.cod "$stage/source-driver.a"
```

Expect twenty lines. `123201423601` encodes the four checked byte positions on valid input. `14395455` encodes the four ordinary error offsets. `22` is the custom failure offset. `526` encodes the two keyword-boundary errors at bytes 5 and 26. `25` reports the leading digit in a frame name, with accepted names `item_2` and `next_3` around the error. `6` reports the missing frame name at EOF. `16` and `17` locate the adjacent and spaced failures after a length. `5473` encodes both short-payload LF errors and the route at `[74,94)` survives. `19` reports EOF inside a partial payload. The next `1` confirms that the space and `#` after the colon are counted payload bytes in ` #x` at `[15,18)`. `37` locates the trailing-junk error after a complete frame prefix and confirms that the preceding frame survives. `1919` checks the two messages at byte 19 and recovery with the combined report. The second `1` checks the rendering of printable and escaped bytes, EOF, and a literal and label with the same spelling. The rendered bytes remain readable after the input region closes. `31` checks the tabbed route and its recovered successor. The `15` checks the colon-only diagnostic and the following route at `[24,44)`. `5213147` combines the four sequence diagnostics above. The `13` checks both error locations, 0 and 13, in the indentation case. The last two `14` results check the different expectations after the space and LF endings. [Name-token input](names.manifest) · [Missing name input](name-at-eof.manifest) · [Short payload at EOF](payload-at-eof.manifest) · [Marked payload](marked-payload.manifest)

[ReadonlySession.cod](ReadonlySession.cod) must reject a write through a readonly session even with a free `move_cursor` available. [ReadonlySnapshotOwner.cod](ReadonlySnapshotOwner.cod) must reject `issue.snapshot_failure()` because the readonly input needs a fresh header and the caller lacks allocation authority in P.

The standalone check exercises imported grammar calls with readonly grammar loans and the run’s writable fixed loans. From the repository root, use the current built booter at both widths.

```sh
for width in 32 64; do
    build/checked/bin/cod-booter --ptr-bits "$width" --check-declarations \
        workloads/level-3/transfer-manifest/IndexedManifest.cod || exit
done
```

The original keyword adapter once failed in standalone checking of the imported `attempt` supplier. The checked booter accepts the original adapter in an isolated copy of the current manifest driver at both widths and reproduces all twenty hosted observations. In particular the shared frame head still backtracks, malformed inline frames stay committed, and the keyword boundary fixture still rejects the two prefixes at bytes 0 and 21. The shipped grammar uses `match_keyword` for this boundary. [Original adapter](https://github.com/e-wrks/cod-seed/blob/68c6aaa753c96b933dd75d528448e97010c54847/workloads/level-3/transfer-manifest/ManifestTokens.cod#L32-L53) · [Declaration fixes](https://github.com/e-wrks/cod-seed/commit/0e2507dae534165e432e47781802b534dbe02c4d)

The fixture checks the renderer's text separately from the structured Megaparsec comparison. The unknown declaration renders as follows.

```text
4:1: error
  unknown declaration
  unexpected "unkno"
  expected "frame" or "route"
```

[CheckDependent.cod](CheckDependent.cod) expects 41. A failed prefix skips
the number and the byte read, even without an index row. On input `4` the smaller policy
rejects. The next arm starts afresh and the larger policy reaches
EOF at 1 with or without a leading `succeed(run)`. Within a sequence,
a failed continuation preserves prior consumption. A thrown assertion
skips the pending assignment and drains the enclosing full scope once.
See the [paired productions](authoring/README.md) for the note syntax.

## Counted payload cost

After building the source-driver archive above, run `./check-count.sh "$stage/source-driver.a"` on Linux. It makes an isolated copy of the manifest caller and replaces only the bounded payload primitive with [one-byte repetition](RepeatedBytes.cod). The caller still looks up the indexed limit just once. The independent primitive checks include an immediate miss, a short read after progress, an empty span and preservation of the preceding span on failure. The full manifest checks include commitment after the header, the original error, recovery and later publication.

[CheckByteCount](CheckByteCount.cod) compares both implementations in one executable. Each batch takes 16 pairs of 65535 bytes requested from a full window and a window one byte short. Both modes include session creation and check the cursor, success or failure, retained span and first missing byte. Each batch must give 2097104. The observer times direct, repeated, repeated, direct in nanoseconds. This isolates the cost of consuming a known count. It excludes loading, indexing, parsing the head and later use of the payload.
