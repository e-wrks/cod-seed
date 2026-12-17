view symbol @live:Context[S,P,N] ∀[const owner S,owner P,owner N];
using "monad" (>>=);
data Read[owner G] <: Parsing { width:UInt64 }
proc (const Read in G).(())() -> Parsed[G,G] ∀[const owner G] {
    behave @print(10:UInt64);
    return readOne(@live)
}
data Score[owner G] <: Parsing { weight:UInt64 }
proc (const Score in G).(())(view item:const Parsed[G,G]) -> UInt64 ∀[const owner G] {
    behave @print(30:UInt64);
    return score(item)
}
proc exercise() -> UInt64 {
    own region g:Arena <- make region {};
    action x:[-> Parsed[g,g]] with Parsing in g = make Read in g { width <- 1:UInt64 };
    action k:[view const Parsed[g,g] -> UInt64] with Parsing in g = make Score in g { weight <- 10:UInt64 };
    action bound = x >>= k;
