proc examine(first:bool, second:bool, view cached:Roots[X,X], view fresh:Roots[Y,Y])
    -> void ∀[const owner X, const owner Y] {
    view a := readPair(first, cached, fresh);
    view b := forward(second, cached, fresh);
    val x <- sameAtom(a.before, a.after);
    val y <- sameAtom(b.before, b.after);
}
