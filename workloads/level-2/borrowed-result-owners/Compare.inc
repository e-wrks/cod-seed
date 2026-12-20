func sameAtom(a:const Tree in O, b:const Tree in O) -> bool ∀[const owner O] {
    return a.atom == b.atom
}

proc compare(first:bool, second:bool, view pair:Roots[X,Y]) -> bool
    ∀[const owner X, const owner Y] {
    const ref a:const Tree in N1 = select(first, pair)
    const ref b:const Tree in N2 = select(second, pair)
    if (N1 is N2) {
        const ref c:const Tree in N1 = b
        return sameAtom(a, c)
    }
    return false
}
