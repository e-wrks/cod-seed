proc span(first:bool, second:bool, view cached:Roots[X,X], view fresh:Roots[Y,Y])
    -> [const owner L within (X,Y), const owner R within (X,Y)] Roots[L,R]
    ∀[const owner X, const owner Y] {
    view a := readPair(first, cached, fresh);
    view b := readPair(second, cached, fresh);
    return { a.before -> before, b.after -> after }
}
