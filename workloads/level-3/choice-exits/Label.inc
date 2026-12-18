proc silent(action selected:[-> UInt64] with Parsing throwing Syntax | Build in G)
    -> UInt64 ∀[const owner G] {
    val result <- 41:UInt64;
    label(() => {{ (result <- apply(selected)):void }},@live.run,@live.issue,"");
    return result
}
data Delegating <: Parsing { n:UInt64 }
proc subchoice(n:UInt64) -> UInt64 {
    own region smaller:Arena <- make region {};
    action w:[-> UInt64] with Parsing throwing Build in smaller = make Second in smaller { n <- n };
    action zero:[-> UInt64] with Parsing in smaller = make Last in smaller { n <- 0:UInt64 };
    action inner = w <|> zero;
    return silent(inner)
}
const proc Delegating.(())() -> UInt64 { return subchoice(self.n) }
