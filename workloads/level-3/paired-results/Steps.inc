type Parsing;
data Step[owner G] <: Parsing { id:UInt64, live:bool }
proc (const Step in G).(())() -> UInt64 ∀[const owner G] {
    behave @print(self.id);
    if (self.live) return self.id;
    return 0:UInt64
}
data Pair[owner G] <: Parsing {
    action left:[-> UInt64] with Parsing in G,
    action right:[-> UInt64] with Parsing in G,
}
proc (const Pair in G).(())() -> UInt64 ∀[const owner G] {
    val n <- self.left();
    if (n == 0) return self.right();
    return n
}
proc (<|>)(action a:[-> UInt64] with Parsing in G, action b:[-> UInt64] with Parsing in G)
    -> action[-> UInt64] with Parsing in G ∀[owner G] {
    action selection:[-> UInt64] with Parsing in G = make Pair in G { left = a; right = b };
    return selection
}
