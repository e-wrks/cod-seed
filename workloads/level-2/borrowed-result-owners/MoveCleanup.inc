proc grow(ref marker:UInt64 in G) -> void ∀[owner G] {
    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in G
    assert growth[1048575] == 7:UInt8;
    (marker <- marker + 1):void
}
proc choose(hit:bool, view pair:Roots[X,Y], ref marker:UInt64 in G)
    -> [const owner T within (X,Y)] ref const Tree in T
    ∀[const owner X, const owner Y, owner G] {
    defer { grow(marker) }
    return select(hit, pair)
}
proc test(width:UInt64) -> void {
    own region red:Area <- make region(width -> ptr_bits) {}
    own region blue:Area <- make region(width -> ptr_bits) {}
    const ref x = make Tree in red { next = null; atom <- 41:UInt64 }
    const ref y = make Tree in blue { next = null; atom <- 53:UInt64 }
    view pair := roots(x, y)
    const ref a:const Tree in L = choose(true, pair, x.atom)
    const ref b:const Tree in R = choose(false, pair, y.atom)
    assert L is red && R is blue
    assert a is x && b is y
    behave @print(a.atom)
    behave @print(b.atom)
}
test(32:UInt64);
test(64:UInt64);
