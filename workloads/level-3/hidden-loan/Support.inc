using symbol "std:io" @print;
region Area {}
data Tree { ptr next:Tree, atom:UInt64 }
array Growth[UInt64]:UInt8
func sameAtom(a:const Tree in O,b:const Tree in O) -> bool ∀[const owner O] {
    return a.atom == b.atom
}
func sameOwner(a:const Tree in O,b:const Tree in P) -> bool ∀[const owner O,const owner P] {
    return O is P
}
func sameTarget(a:const Tree in O,b:const Tree in P) -> bool ∀[const owner O,const owner P] {
    return a is b
}
proc flag(value:bool) -> void {
    behave @print(if (value) { 1:UInt64 } else { 0:UInt64 })
}
