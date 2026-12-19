# Changing a manifest grammar

> **Current private replay.** The current limits patch removes the rewind from the pinned input. Both frame orders work. Only the archived baseline still reinstates a rewind. The new CoD probe lives beside the driver. See [the staged library and comparison](../../parser-backtracking). The consumption-based traces and costs below describe [the earlier snapshot](https://github.com/e-wrks/cod-seed/tree/7da160a/workloads/level-3/transfer-manifest/authoring).

[Borrowing the parser context](views/README.md) compares an explicit
lexical record with a view symbol in both complete productions.

[Scoped rejection](reject/README.md) tests a straight-line number binding,
nested rollback and recovery with one bottom-returning here symbol. It
keeps the installed library and manifest API intact.

[One number parser in three positions](entry/README.md) tests a fresh
alternative, a prefix and a shared manifest production. It compares
the complete edit and supporting work against the earlier readers.

[Feeding a parsed value to the next rule](Dependent.md) compares the
current productions with the earlier edits below. It includes the operator
rank caller, fresh alternatives and the unsuccessful designs.

Run `bash workloads/level-3/transfer-manifest/authoring/check.sh` in the
built checkout with GHC, Megaparsec 9.8.3, Python 3 and GNU patch.
The script stages each edit in a private directory so that the original
manifest reader still has its three original alternatives and expected sets.

Start with [InlineFrame at 16e6c8e](https://github.com/e-wrks/cod-seed/blob/16e6c8e/workloads/level-3/transfer-manifest/InlineFrame.cod), [Manifest](../Manifest.cod)
and [Reference.hs](../Reference.hs). Each patch includes the complete
production and import changes to the two readers. The driver and observer
stay fixed.

| Edit | Candidate and Megaparsec | CoD on the library at 119ffe1 |
| --- | --- | --- |
| Read frame bodies up to 65535 bytes and notes up to three | [limits](limits.diff) | Apply limits then [baseline-limits](baseline-limits.diff) to make the count rule local and expand the choices |
| Accept `copy dispatch from notice` as an alias | [copy](copy.diff) | [baseline-copy](baseline-copy.diff) |
| Move route before copy | [reorder](reorder.diff) | [baseline-reorder](baseline-reorder.diff) |

The script archives the original sources at 16e6c8e for the two historical
edits. The dependent path also runs the [current productions](../InlineFrame.cod)
and [tokens](../ManifestTokens.cod) in place of the corresponding modules.
The entry trial uses those tokens with its own [productions](entry/InlineFrame.cod)
and [number parser](entry/Number.cod). Its policy test runs even without
the optional paper archive.
With the optional archived `papers/examples/dependent-rules` directory as
argument it checks [15 observations](Observe.cod) on every path against
[the reference](https://github.com/e-wrks/cod-effects/tree/1874d95/papers/examples/dependent-rules).

The rejection path runs [two more drivers](reject/README.md) and the
same three edits. A [#20 archive](https://github.com/e-wrks/cod-effects/tree/6719bea/papers/examples/dependent-rules)
also supplies the factored control by patching the entry grammar.

All five paths (six with the factored control) produce identical Haskell manifest sources at each step. All run
against [fixed expectations](changes.expected), first 15 rows, then all 21
in either order. Success rows report the declaration, name and value spans,
each as first and past offsets. Failures report the byte offset and sorted
expected items or a custom message. The comparison omits unexpected text.
[Edits](Edits.cod) checks publication and registration counts, consumed
failure past the head, the previous frame name and the previous payload
and target ends on failure.

The `note` and `frame` branches produce the same typed result. Their
separators differ. In the historical candidate both pass the limit, length
label, overflow message and byte label at one call. [counted_line_bytes](../../../../booter/library/pcl/ByteStream.cod)
requires a covering index for the payload start. It keeps the length hint
through the separator, obtains one line bound, and publishes the span only
on complete success. A short payload stops at LF. The decimal and separator
have already committed. Compare `[12x]` with `[12 x]` at 201 and 218.
The first still expects a length continuation. Zero consumes no payload.
The three bytes of 界 fit both policies.

The [additional eight rows](trivia.manifest) run after every edit. Both
lengths consume spaces and tabs before the delimiter. Adjacent junk at 32
keeps both the decimal hint and the colon. After whitespace at 42 only
the colon remains, reported at 43. The colon itself consumes no trailing
trivia. The final two-byte payload starts with a space at 111 and ends
after `x` at 113. See the [expected offsets and labels](trivia.expected).

The new alias shares the existing reference draft and publication branch.
Only the inline head through the opening bracket is speculative. The alias
at 223 still succeeds, the malformed inline length fails at 258, and the
new syntax at 270 produces an alias. Junk at 320 must leave that alias in
place. Changing branch order preserves the failures and the later route and
alias. The added vocabulary changes the expected set on unrelated misses.
See [CoD v0.4.0 Parser](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md).
