proc demo(first:bool, second:bool) -> UInt64 {
    own region x:Area <- make region {};
    own region y:Area <- make region {};
    const ref c1 = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref c2 = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref f1 = make Tree in y { next = null; atom <- 43:UInt64 };
    const ref f2 = make Tree in y { next = null; atom <- 41:UInt64 };
    view cached := roots(c1,c2);
    view fresh := roots(f1,f2);
    view a := readPair(first, cached, fresh);
    view b := forward(second, cached, fresh);
    behave @print(if (sameAtom(a.before, a.after)) { 1:UInt64 } else { 0:UInt64 });
    behave @print(if (sameAtom(b.before, b.after)) { 1:UInt64 } else { 0:UInt64 });
    (c2.atom <- 47:UInt64):void;
    (f1.atom <- 53:UInt64):void;
    behave @print(a.before.atom);
    behave @print(a.after.atom);
    behave @print(b.before.atom);
    return b.after.atom
}
behave @print(demo(true,false));
behave @print(demo(false,true));
