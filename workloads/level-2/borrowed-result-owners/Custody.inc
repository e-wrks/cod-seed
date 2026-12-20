proc release(own region scratch:Area) -> void {}

proc useAfterChoice(flag:bool) -> void {
    own region red:Area <- make region {}
    own region blue:Area <- make region {}
    const ref x = make Tree in red { next = null; atom <- 41:UInt64 }
    const ref y = make Tree in blue { next = null; atom <- 47:UInt64 }
    view pair := roots(x, y)
    const ref a:const Tree in R = select(flag, pair)
    if (R is not red) { return }
    release(blue)
    behave @print(a.atom)
}
useAfterChoice(true);
useAfterChoice(false);
