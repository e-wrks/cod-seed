# Nominal brands

These are checked booter workloads for the [working design after v0.4.0](https://github.com/e-wrks/cod-lang/commit/12ee1cad9401a4ddfb140fd42c668e2a5aa79d9f). Run from the repository root.

```sh
bash workloads/level-2/nominal-brands/check.sh build/bin/cod-booter
bash workloads/level-2/nominal-brands/check.sh build/checked/bin/cod-booter
```

The script checks declarations and runs each command in a temporary copy. It uses the existing [stock import](../bin-keys/FirstSpelling.cod), [comparison helper](../knowhow/equality/Diff.cod) and [traversal](../booter-cli/public-cursor/Traversal.cod). The traversal selects the bundled Iterable declaration. The regional stock controls vary the affected owners between 32 and 64 bits.

## Which behavior travels with a brand?

[Total](Total.cod) adds two Row values through the alias Seat. A plain import lacks a hash method. Selecting the UInt64 view in the caller, declaring module or intermediate publisher gives a UInt64 hash of 16. A sibling selecting the plain Row remains unable to call the method. A constrained hash helper can use the standard implementation at that demand. [Brand visibility](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/Modules.md#brand-visibility)

[OtherHash](OtherHash.cod) returns 97. Two independent brands with different published methods give 16 + 97. Repeating one selection through aliases gives 16 + 7. Bringing both competing definitions to a single Row is a conflict in either order, even without a call.

[Spelling](Spelling.cod) checks the bytes of `str(code)` and `code ++ "!"` for the [guide's stock key](https://github.com/e-wrks/cod-lang/blob/12ee1ca/docs/IdiomaticCoD.md#keep-the-first-spelling-of-a-bin-code). Its function uses an explicit String projection. The procedure can select the general rendering overload. [Traverse](Traverse.cod) sees two runes, including a four-byte rocket, through both direct and bounded iteration. The client imports only the renamed brand from [Words](Words.cod). [Derived methods](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/Calls.md#methods-of-a-nominal-brand)

## In the declaring module

[Render](Render.cod) checks the bytes of A1, its quoted spelling and A1! and prints 65, 4 and 3. [Hash](Hash.cod) compares the selected method with the constrained helper on the same key. Its control selects only the helper, compares with the projected String and checks that direct lookup still needs the String view. No fixed hash value is required. [Building and rendering](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/libraries/String.md#building-and-rendering)

The script repeats these calls, traversal, exact stock and both comparisons with private and exported local declarations. It also checks a forward synonym, two distinct defining modules, an opaque declaration, a procedure-only body and a failed comparison. The local numeric control calls the constrained helper on the branded sum without selecting a direct UInt64 method.

## Which comparison runs?

The script first runs the opaque key. It then changes the stock declaration to `type AsciiBinCode =: String`, selects String from the interfaces module and removes the explicit Hashable relation. The folded override keeps A1 with value 3 followed by B2 with value 2. The exact String audit retains three entries. Removing A1 and reinserting a1 puts the new spelling last. The stock exercises retain the chosen operations across forwarding, re-export, growth and both orders of exact and folded clients. A failed comparison leaves the pending update untouched.

[Standard](Standard.cod) uses exact equality and [ExactStock](ExactStock.cod) keeps two distinct spellings. The stock variant selecting only the folded operation uses standard equality under the constrained helper. The enriched head supplies the override to that helper. The head alone introduces no bare operation. [Selecting knowhow implementations](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/Modules.md#selecting-knowhow-implementations)

[Pair](Pair.cod) uses [a length comparison](Bytes.cod) with two explicit String positions. Substitution replaces both positions together. Raw text paired with a brand, two different brands and an opaque key all fail. The procedure variant prints 17 twice and the caller prints 41. The failing variant reaches the original bounds error. [Bounded](Bounded.cod) exercises a separate conditional block whose second input still requires Iterable[Rune]. [Deriving knowhow](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/Calls.md#deriving-knowhow-for-a-nominal-brand)

## Local implementations

[Folded](Folded.cod) deliberately gives every key the same hash, 97. [Direct](Direct.cod) compares A1 with a1, then with B2. The script runs the same operations with private and exported implementations in the client, including through the constrained helpers. In FirstSpelling it calls `stock.put` directly to keep a single Code identity. The stock still has two entries after the update. The script also replaces 97 with the hash from [AsciiKeys](../bin-keys/AsciiKeys.cod) and checks both the short receiver and the explicit readonly owner. [Methods of a nominal brand](https://github.com/e-wrks/cod-lang/blob/12ee1ca/spec/Calls.md#methods-of-a-nominal-brand)

A provider can export a public check using private operations. When the provider exports Code alone as well, a client selecting Code and the check still gets the backing operations. The comparison inside the check folds case. The importing client keeps A1 and a1 distinct.

[MixedComparison](MixedComparison.cod) deliberately has two answers for Code,Code. The length comparison derives from String,String and the folded comparison derives from Code,String. Changing selection order cannot break the tie. An explicit Code,Code wins. Changing the second type of the folded comparison to an opaque Badge leaves length as the sole answer, so a and B match. With the folded block alone, the script checks its written mixed call and its derived call.

## Amounts

[CoD v0.4.0 numeric inference](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Source.md#numeric-inference-and-text-literals) applies to both the substituted V in `stock.put` and the fixed UInt64 in `ForwardTable.post`. The script removes the amount annotations in FirstSpelling and runs both paths. Both must still print 41 twice. A negative amount and an explicitly signed amount fail independently.

ExactStock writes A1, a1 and A1 again. It checks that A1 now holds 3 and prints the entry count 2. Bare amounts work for both Code and String. A separate String run stores and reads the full UInt64 maximum under a UInt8 default.

## Coverage

The tests cover builtin views with checked entries, local and imported nominal String brands, numeric word receivers and unary or binary knowhow heads. The C++ translator bootstraps the compiler. These commands require the CoD booter for execution.

These local controls use niladic readonly hash methods and concrete comparison blocks with two borrowed text inputs. A numeric Row still derives its selected UInt64 hash. Declaring a method directly on the numeric brand and carrying an incoming scalar requirement on a comparison remain separate compiler limits.
