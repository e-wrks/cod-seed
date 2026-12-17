using "monad" pure;
using "./Identity.cod" keep;
using symbol "std:io" @print;
using "std:exceptions" Exception;
data Fault <: Exception { mark:UInt64 }
array Growth[UInt64]:UInt64
region Store {}
data Tree { ptr next:Tree, atom:UInt64 }
func sameOwner(a:const Tree in O,b:const Tree in P) -> bool ∀[const owner O,const owner P] { return O is P }
func sameTarget(a:const Tree in O,b:const Tree in P) -> bool ∀[const owner O,const owner P] { return a is b }
func sameAtom(a:const Tree in O, b:const Tree in O) -> bool ∀[const owner O] { return a.atom == b.atom }
func get(t:const Tree in O) -> ref const Tree in O ∀[const owner O] { return t }
type Parsing;
data Step[owner G] <: Parsing { id:UInt64, hits:UInt64 }
proc (const Step in G).(())() -> UInt64 throwing Fault ∀[const owner G] {
    behave @print(self.id);
    if (self.hits == 0) return 0:UInt64;
    if (self.hits == 88) return 3:UInt64;
    if (self.hits == 99) {{ defer { behave @print(90:UInt64) }; throw Fault { mark <- 91:UInt64 } }};
    return self.id
}
data Pair[owner G] <: Parsing {
    action left:[-> UInt64] with Parsing throwing Fault in G,
    action right:[-> UInt64] with Parsing throwing Fault in G,
}
proc (const Pair in G).(())() -> UInt64 throwing Fault ∀[const owner G] {
    val n <- self.left();
    if (n == 0) { return self.right() };
    return n
}
proc (<|>)(action a:[-> UInt64] with Parsing throwing Fault in G,
    action b:[-> UInt64] with Parsing throwing Fault in G)
    -> action[-> UInt64] with Parsing throwing Fault in G ∀[owner G] {
    action selection:[-> UInt64] with Parsing throwing Fault in G = make Pair in G { left = a; right = b };
    return selection
}
