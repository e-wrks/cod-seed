# Unicode 18.0.0 in source and parser rules

Run with a regular [bootstrap](../../../README.md#build-on-linux-x86-64).

```sh
python3 -B workloads/level-2/unicode-profile/check.py build
python3 -B workloads/level-2/unicode-profile/check.py build build/checked/bin/cod-booter
bash workloads/level-3/parser-backtracking/check.sh build
```

[Names](Names.cod) keeps two canonically equivalent spellings distinct
and reads the symbol `@价格`. [Scan](Scan.cod) checks byte offsets for
names, mixed symbols, excluded characters and structural tokens. Both
it and [Profile](Profile.cod) run through trusted translation and the
checked booter. Profile encodes every Unicode scalar, decodes its UTF-8
bytes and prints each classification change. Its output digest is from
the direct property-set calculation in [generate.py](generate.py),
before page compression. [Lexemes](Lexemes.cod) uses the checked
compiler to exercise predicate and literal calls, including a keyword
before malformed input. On rejection each Rune predicate reports the
whole unexpected scalar at its original byte offset. A malformed lead
byte spans one byte and EOF spans none. A one-byte literal mismatch
still reports one byte. Replacing a Rune predicate with a procedure
must fail without writing either provider.

[Source § Unicode names and operator characters](https://github.com/e-wrks/cod-lang/blob/v0.6.0/spec/Source.md#unicode-names-and-operator-characters)
defines the profile. It gives 158,713 starts, 161,811 continuations
including starts, and 9,411 operator characters. The seed and CoD
tables encode the same 2,041 pages of 128 scalars. There are 244
distinct pages. The two-nibble page number and paired two-bit classes
use 19,698 ASCII bytes per table. Values beyond the last occupied page
have no role. The booter keeps its direct ASCII path and shares the
[non-ASCII predicates](../../../booter/library/pcl/Characters.cod) with
[Parsing](../../../booter/library/pcl/Parsing.cod). The trusted
translator uses its own generated copy. The Unicode property inputs
are needed only to regenerate or compare the checked-in data.

Place [DerivedCoreProperties.txt](https://www.unicode.org/Public/18.0.0/ucd/DerivedCoreProperties.txt)
and [extracted/DerivedGeneralCategory.txt](https://www.unicode.org/Public/18.0.0/ucd/extracted/DerivedGeneralCategory.txt)
at those paths under a scratch directory. Run
`python3 -B workloads/level-2/unicode-profile/generate.py "$ucd"` to
check the hashes and both generated files. Add `--write` to regenerate.
See the [Unicode data license](UNICODE-LICENSE.txt).

A complete symbolic spelling is a lexical fact. It does not establish
a fixity or method. The existing source operator repertoire remains
bounded. The [dynamic operator reader](../../level-3/operator-declarations)
uses its own learned vocabulary and keeps the complete byte spelling.
