view symbol @live:Context[S,P,N] ∀[const owner S,owner P,owner N];
data Read[owner G] <: Parsing { width:UInt64 }
proc (const Read in G).(())(view it:Context[S,P,N]) -> Parsed[S,N] ∀[const owner G,const owner S,owner P,owner N] {
    return readOne(it)
}
data Score[owner G] <: Parsing { weight:UInt64 }
proc (const Score in G).(())(view item:const Parsed[S,N]) -> UInt64 ∀[const owner G,const owner S,const owner N] {
    return score(item)
}
data Bound[owner G] <: Parsing {
    ref reader:Read,
    ref scorer:Score,
}
proc (const Bound in G).(())() -> UInt64 ∀[const owner G] {
    action read:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]] with Parsing in G = self.reader;
    action next:[view const Parsed[S,N] -> UInt64 ∀[const owner S,const owner N]] with Parsing in G = self.scorer;
    view item := read(@live);
    behave @print(20:UInt64);
    defer {
        behave @print(21:UInt64);
        item.past <- 7:UInt64;
        revise(@live.node);
        at(3:UInt64)
    }
    return next(item)
}
proc exercise(stage:UInt64) -> UInt64 {
    own region g:Arena <- make region {};
    const ref reader = make Read in g { width <- 1:UInt64 };
    const ref scorer = make Score in g { weight <- 10:UInt64 };
    action bound:[-> UInt64] with Parsing in g = make Bound in g { reader = reader; scorer = scorer };
    behave @print(9:UInt64);
    effect @fail <- stage;
