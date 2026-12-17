view symbol @live:Context[S,P,N] ∀[const owner S,owner P,owner N];
data Read[owner G] <: Parsing { width:UInt64 }
proc (const Read in G).(())(view it:Context[S,P,N]) -> Parsed[S,N] ∀[const owner G,const owner S,owner P,owner N] {
    behave @print(10:UInt64);
    return readOne(it)
}
data Score[owner G] <: Parsing { weight:UInt64 }
proc (const Score in G).(())(view item:const Parsed[S,N]) -> UInt64 ∀[const owner G,const owner S,const owner N] {
    behave @print(30:UInt64);
    return score(item)
}
data Bound[owner G] <: Parsing {
    action read:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]] with Parsing in G,
    action scoreIt:[view const Parsed[S,N] -> UInt64 ∀[const owner S,const owner N]] with Parsing in G,
}
proc (const Bound in G).(())() -> UInt64 ∀[const owner G] {
    action read:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]] with Parsing in G = self.read;
    action next:[view const Parsed[S,N] -> UInt64 ∀[const owner S,const owner N]] with Parsing in G = self.scoreIt;
    view item := read(@live);
    return next(item)
}
proc exercise() -> UInt64 {
    own region g:Arena <- make region {};
    const ref reader = make Read in g { width <- 1:UInt64 };
    const ref scorer = make Score in g { weight <- 10:UInt64 };
    action x:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S,owner P,owner N]] with Parsing in g = reader;
    action k:[view const Parsed[S,N] -> UInt64 ∀[const owner S,const owner N]] with Parsing in g = scorer;
    action bound:[-> UInt64] with Parsing in g = make Bound in g { read = x; scoreIt = k };
