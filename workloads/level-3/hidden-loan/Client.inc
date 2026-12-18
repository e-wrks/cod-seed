proc demo(firstLeft:bool, firstHit:bool, secondLeft:bool, secondHit:bool) -> void {
    own region x:Area <- make region {};
    own region y:Area <- make region {};
    const ref left = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref right = make Tree in y { next = null; atom <- 41:UInt64 };
    const ref a:const Tree in N1 = lookup(firstLeft, firstHit, left, right);
    const ref again = a;
    const ref b:const Tree in N2 = lookup(secondLeft, secondHit, left, right);
    left.atom <- 53:UInt64;
    right.atom <- 59:UInt64;
    val equal <- N1 is N2 && sameAtom(a,b);
    flag(N1 is N2);
    flag(a is again);
    flag(a is b);
    flag(equal);
    behave @print(a.atom);
    behave @print(b.atom)
}
