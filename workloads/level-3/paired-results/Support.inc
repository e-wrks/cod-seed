using symbol "std:io" @print;
region Area {}
data Tree { ptr next:Tree, atom:UInt64 }
view Roots[owner L,owner R] {
    const ref before:const Tree in L,
    const ref after:const Tree in R,
}
func roots(a:const Tree in L,b:const Tree in R) -> Roots[L,R] ∀[const owner L,const owner R] {
    return { a -> before, b -> after }
}
func sameAtom(a:const Tree in O, b:const Tree in O) -> bool ∀[const owner O] {
    return a.atom == b.atom
}
func sameOwner(a:const Tree in O, b:const Tree in P) -> bool ∀[const owner O,const owner P] {
    return O is P
}
func equalIfShared(a:const Tree in O, b:const Tree in P) -> bool ∀[const owner O,const owner P] {
    if (O is not P) return false;
    return a.atom == b.atom
}
