region Area {}
array Growth[UInt64]:UInt8

func roots(a:const Tree in A, b:const Tree in B) -> Roots[A,B] ∀[const owner A, const owner B] {
    return { a -> before, b -> after }
}

proc keep(x:const Tree in X) -> ref const Tree in X ∀[const owner X] {
    own region scratch:Area <- make region {}
    const ref y = make Tree in scratch { next = null; atom <- 91:UInt64 }
    view mixed := roots(x, y)
    return preferLongLived(false, mixed)
}

proc demo(width:UInt64) -> void {
    own region red:Area <- make region(width -> ptr_bits) {}
    own region blue:Area <- make region(width -> ptr_bits) {}
    const ref x = make Tree in red { next = null; atom <- 41:UInt64 }
    const ref y = make Tree in blue { next = null; atom <- 41:UInt64 }
    const ref z = make Tree in red { next = null; atom <- 41:UInt64 }
    view pair := roots(x, y)
    view shared := roots(x, z)
    const ref a:const Tree in Left = select(true, pair)
    const ref b:const Tree in Right = select(false, pair)
    const ref unnamed = select(false, pair)
    const ref kept = keep(x)
    assert !compare(true, false, pair)
    assert compare(true, false, shared)
    const ref storage = make Growth(1048576:UInt64, 9:UInt8) in red
    const ref storage2 = make Growth(1048576:UInt64, 8:UInt8) in blue
    assert storage[0] == 9:UInt8 && storage2[0] == 8:UInt8
    const ref c:const Tree in Other = select(false, shared)
    const ref fresh:const Tree in Again = select(true, pair)
    assert Left is red && Right is blue
    assert Left is not Right && Left is Other
    assert a is not b && a is not c
    assert a is fresh && b is unnamed
    assert compare(true, true, pair) && compare(false, false, shared);
    (x.atom <- 43:UInt64):void;
    (y.atom <- 47:UInt64):void;
    (z.atom <- 53:UInt64):void
    assert !compare(true, false, shared)
    const ref cached = preferLongLived(false, pair)
    const ref live = preferLongLived(false, shared)
    behave @print(a.atom)
    behave @print(b.atom)
    behave @print(c.atom)
    behave @print(kept.atom)
    behave @print(cached.atom)
    behave @print(live.atom)
}
demo(32:UInt64);
demo(64:UInt64);
