view symbol @live:Context[S,P,N] ∀[const owner S,owner P,owner N];
using "monad" (>>=);
data Read <: Parsing { width:UInt64 }
const proc Read.(())() -> UInt64 {
    view item := readOne(@live);
    return item.past
}
data Score <: Parsing { weight:UInt64 }
const proc Score.(())(saved:UInt64) -> UInt64 {
    behave @print(20:UInt64);
    defer { behave @print(21:UInt64); revise(@live.node); at(3:UInt64) }
    return scoreParts(saved,@live.node)
}
proc exercise(stage:UInt64) -> UInt64 {
    own region g:Arena <- make region {};
    action x:[-> UInt64] with Parsing in g = make Read in g { width <- 1:UInt64 };
    action k:[UInt64 -> UInt64] with Parsing in g = make Score in g { weight <- 10:UInt64 };
    action bound = x >>= k;
    behave @print(9:UInt64);
    effect @fail <- stage;
