proc check(a:const Tree in O, ref cache:Tree in O) -> void ∀[owner O] {
    const ref again = a;
    flag(sameTarget(a,again));
    const ref wide = make Growth(1048576:UInt64,7:UInt8) in O;
    flag(sameTarget(a,again))
}
proc demo() -> void {
    own region x:Area <- make region {};
    const ref left = make Tree in x { next = null; atom <- 41:UInt64 };
    check(left,left)
}
demo();
