proc replace(view pair:Roots[X,Y]) -> [const owner T within (Y,X)] ref const Tree in T
    ∀[const owner X, const owner Y] {
    defer { return pair.after }
    return pair.before
}

proc cancel(view pair:Roots[X,Y]) -> [const owner T within (X,Y)] ref const Tree in T
    ∀[const owner X, const owner Y] {
    const ref row = make Growth(1:UInt64, 0:UInt8)
    defer { row[1:UInt64]:void }
    return pair.before
}

proc publish() -> UInt64 {
    own region red:Area <- make region {}
    own region blue:Area <- make region {}
    const ref x = make Tree in red { next = null; atom <- 41:UInt64 }
    const ref y = make Tree in blue { next = null; atom <- 47:UInt64 }
    view pair := roots(x, y)
    const ref result:const Tree in R = replace(pair)
    assert R is blue
    behave @print(result.atom)
    val pending <- 73:UInt64
    try {
        const ref lost = cancel(pair);
        (pending <- lost.atom):void
    } catch (err:const UnhandledDeferError) { return pending };
    return 0:UInt64
}
behave @print(publish());
