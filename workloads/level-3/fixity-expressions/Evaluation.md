# Choosing how to parse a cost expression

Use the typed expression loop for these two line grammars when nesting depth is input-dependent. Keep ordinary composition for short productions and the existing open-expression callers. A fixed grammar written by hand remains a useful speed control. **The public loop bounds the measured native stack and loses on throughput in several common cases.** Its depth behavior alone does not settle a production parser choice.

## What the author supplies

[CostParser](CostParser.cod) supplies a byte scanner, trivia and a construction step. [CostAtom](CostAtom.cod) decides between a quoted atom, a plain name and a named opener. [NumericTerms](../authored-operators/NumericTerms.cod) supplies a decimal reader and a scanner for the whole symbolic token. It has no named-call actions. Both select the operator meaning at the original row and occurrence. In [Megaparsec](Reference.hs), the author can recur directly into the expression parser, use `sepBy` for arguments and return independent values. The CoD author manages more storage explicitly.

- Create empty `ExpressionDrafts` in the result owner for each live phrase. Initialize `first`, `active` and `draft` to null. The two links are maintained by pcl. Keep a live parse session, issue and operator span, plus a typed result slot. A nested invocation needs its own workspace.
- Supply `build_terms` with atom, group and binary constructors. A successful constructor publishes exactly one node. The grammar passes the typed output and operator token through the step. A call opener sets `call` and `name_past`. Use `build_arguments` after the term builder. Reset the mutable list cursors on reuse and keep the published list independent.
- Choose the completion boundary. On the open path the caller keeps the exit expectations and finishes the delimiter. On the line path the library owns the exit. Clear a failed draft and publish only after acceptance. A zero index offset can designate a real LF or EOF.
- Use ordinary choice, labels and recovery outside the loop. The [manifest](../transfer-manifest/InlineFrame.cod) needs a count read during parsing. It keeps the original failure at byte 47 when rewinding to zero and resumes at 23 after recovery. Replacing the bounded payload step with [one-byte repetition](../transfer-manifest/RepeatedBytes.cod) preserved the results and incurred a call per byte.

[CheckPublicExit](../authored-operators/CheckPublicExit.cod) compares open `infix_phrase` with `expression_phrase`. Both leave the real LF at 11 for the caller. Both expose the inner empty set, then the saved star and the final ordered alternatives. The typed binary hook first reenters the same grammar with a fresh session and destination. [CheckPending](CheckPending.cod) checks refusal inside a call and independent sibling lists. [Tooling](Tooling.cod) still inserts two missing expressions and preserves the following valid return. The depth result excludes recursive evaluation of a finished tree and arbitrary work inside hooks.

The [prebuilt reader](reader/README.md) supports a closed set of operations. The reader checks the required quote and group operations, which retain their fixed implementation. It validates a shared name leaf and its conversion and can execute a changed branch after compilation. It cannot load arbitrary grammar code. The generic pair control instead accepts differently laid out children at compile time. Neither result establishes a general typed grammar image.

## Comparable work

See [the driver and build instructions](README.md#depth-and-repeated-parsing), [CoD v0.4.0 Parser](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Parser.md), [explicit tail transfer](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/ResultsAndCleanup.md#explicit-tail-transfer) and [the research question](https://github.com/e-wrks/cod-effects/issues/10). The observations below used Linux x86-64 on a Ryzen 7 3700X, the checked booter from 58076d8 in normal mode, clang 23.1.7 for the observer and link, GHC 9.10.3 with `-O2`, Megaparsec 9.8.3 and parser-combinators 1.3.0.

The [rotated batches](https://github.com/e-wrks/cod-effects/blob/a4679fe73e1b92bf12c0936b5d09e68fc733391b/papers/examples/ParsingComparison.csv) used c30e088 with 1,000 operations, five launches with five verified parses each. Columns give median milliseconds per verified parse. Brackets give the range of the five batch means. Time excludes compilation, file loading and process startup. All implementations check the same trees, spans and recovery offset. The handwritten parser omits full diagnostics and quotations. The Haskell check forces published values but does not force every unused diagnostic field.

| Input | Tagged recursion | Transfer wrapper | Typed loop | Handwritten | Megaparsec |
| --- | ---: | ---: | ---: | ---: | ---: |
| Nested calls | 14.30 | 14.07 | 7.95 [7.70–8.24] | 3.98 | 4.96 [4.79–6.72] |
| Groups | 10.39 | 8.81 | 3.11 [2.89–3.50] | 1.86 | 3.03 [2.69–3.89] |
| Sibling arguments | 6.82 | 7.15 | 7.65 [7.28–7.88] | 1.16 | 2.62 [2.54–2.89] |
| Additions | 6.40 | 6.67 | 8.37 [7.99–8.75] | 1.38 | 2.67 [2.37–2.86] |
| Powers | 8.35 | 7.54 | 6.49 [6.27–7.90] | 1.83 | 2.07 [1.84–2.16] |
| Missing close | 15.15 | 14.12 | 8.52 [7.48–9.15] | 3.41 | 5.13 [4.53–5.75] |

The wrapper experiment uses a separate matched ordinary control because a transfer changes the internal calling convention. At 64 calls transferring the wrapper saved 14,336 sampled bytes against that control. It saved zero on powers. At 1,000 calls recursion still sampled 19,634,864 bytes, transfer 17,630,688 and handwritten 9,290,832. Those runs used a 64 MiB native budget.

## Where the bytes go

The extended driver measured the direct loop and both reader modes at 8, 64, 1,000 and 100,000 under a 512 KiB native limit. The sampled span stayed at 62,592 bytes for the direct loop and 64,672 for the reader. These are lower bounds from reservation sites. GHC completed the same shapes with `GHC_STACK=128k` under the same native limit. That is a separate runtime limit, not a high-water measurement.

The table gives bytes per parse at 100,000 with 64-bit regional links. P and N are used extents for the parse and result regions. Requests sum reservation sizes observed at the generated object's calls in one parse. The live expression column counts reachable expression nodes and argument records, excluding the declaration and file roots. These inferred payload sizes use the measured slopes for a 48-byte Expr, 16-byte Argument and 8-byte Arguments. The pending column counts unfinished levels above the root from the input shape, independent of the number of nodes already built.

| Input | Peak pending | P | N | Live expression | Requested |
| --- | ---: | ---: | ---: | ---: | ---: |
| Nested calls | 100,000 | 28,800,552 | 12,000,160 | 7,200,048 | 38,000,647 |
| Groups | 100,000 | 9,600,528 | 4,800,160 | 4,800,048 | 14,400,623 |
| Sibling arguments | 1 | 32,000,840 | 6,400,280 | 6,400,120 | 34,701,027 |
| Additions | 1 | 22,400,504 | 9,600,192 | 9,600,048 | 29,700,645 |
| Powers | 100,000 | 20,000,528 | 12,800,160 | 9,600,048 | 31,900,623 |
| Missing close | 100,000 | 28,801,152 | 12,000,176 | 48 | 38,001,242 |

The missing close leaves only one name reachable. Allocations for the abandoned tree stay in N until release. A flat list also retains diagnostic work despite having a single unfinished call. The [early protocol](https://github.com/e-wrks/cod-seed/tree/pcl/loop-protocol-trial) spent another 3,199,968 N bytes on additions by losing the spare root after a pop. Immediate group closing saves about 19.2 MB in P. Delaying other expectations would have to preserve the caller's observations across a callback, a rescan and any subsequent conflict.

One extended batch of three parses per shape gave direct peak RSS of 16,148–42,088 KiB versus 100,708–299,380 KiB for GHC. For calls the direct mapped capacities were 4,096/28,803,072/12,001,280 bytes for grammar, P and N. GHC observed 116,340,432 live bytes at GC and 8,649,731,504 cumulative allocated bytes across three parses. The counters have different scopes. The direct executable was 912,872 bytes, the reader 966,504 and the GHC executable 6,081,640. The file sizes include different linked support.

The reader used 648 grammar bytes versus 256 direct. Median grammar setup across 24 processes per route was about 44 µs for row lookup, 46 µs for the prepared branch and 21 µs direct. Both reader paths include opening the graph file. GHC forced the parser only to weak head normal form at setup. The driver reports file time and wall time through exit independently. At 100,000 groups the direct batch averaged 283 ms versus 398 ms in Haskell. On additions the same batch averaged 814 ms versus 286 ms. Treat the single batches as observations, not a stable ranking.

Keep linear spelling lookup for the current vocabularies. In the [first-byte experiment](https://github.com/e-wrks/cod-seed/tree/pcl/dispatch-trial), row distribution and order changed which lookup won. Resolving the named edge early also left most of the work intact. Before a production decision, profile repeated expectation creation, per-token callbacks and retention of abandoned ASTs. Any faster route must still preserve the four outcomes, exact diagnostic sites and declaration publication.
