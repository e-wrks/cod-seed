proc demo() -> void {
    own region x:Area <- make region {};
    own region y:Area <- make region {};
    const ref left = make Tree in x { next = null; atom <- 41:UInt64 };
    const ref right = make Tree in y { next = null; atom <- 41:UInt64 };
    view first := lookup(true,true,left,right);
    val pending <- 41:UInt64;
    try {
        view second := lookup(false,false,left,right);
        behave @print(88:UInt64);
        (pending <- second.b.atom + 100:UInt64):void
    } catch (bad:const UnhandledDeferError) { behave @print(99:UInt64) };
    left.atom <- 53:UInt64;
    behave @print(first.a.atom);
    behave @print(pending)
}
demo();
