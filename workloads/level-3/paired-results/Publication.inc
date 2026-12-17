using "std:exceptions" UnhandledDeferError;
array Words[UInt64]:UInt64
proc deliver(view pair:Roots[X,X],i:UInt64) -> Roots[X,X] ∀[const owner X] {
    const ref one = make Words(1:UInt64, 17:UInt64);
    defer { behave @print(90:UInt64); one[i]:void };
    return { pair.before -> before, pair.after -> after }
}
proc late(view x:Roots[X,X],view y:Roots[Y,Y],idx:UInt64) -> Roots[X,Y] ∀[const owner X, const owner Y] {
    view a := deliver(x,0:UInt64);
    view b := deliver(y,idx);
    return { a.before -> before, b.after -> after }
}
proc demo(i:UInt64) -> UInt64 {
    own region x:Area <- make region {};
    own region y:Area <- make region {};
    const ref c1 = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref c2 = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref f1 = make Tree in y { next = null; atom <- 43:UInt64 };
    const ref f2 = make Tree in y { next = null; atom <- 59:UInt64 };
    view cached := roots(c1,c2);
    view fresh := roots(f1,f2);
    val pending <- 41:UInt64;
    try {
        view z := late(cached,fresh,i);
        behave @print(1:UInt64);
        (pending <- z.before.atom + z.after.atom):void
    } catch (miss:const UnhandledDeferError) { behave @print(99:UInt64) };
    return pending
}
behave @print(demo(0:UInt64));
behave @print(demo(1:UInt64));
