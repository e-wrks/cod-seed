proc forward(hit:bool, view cached:Roots[X,X], view fresh:Roots[Y,Y])
    -> [const owner N within (X,Y)] Roots[N,N]
    ∀[const owner X, const owner Y] {
    return readPair(hit, cached, fresh)
}
