proc readPair(hit:bool, view cached:Roots[X,X], view fresh:Roots[Y,Y])
    -> [const owner N within (X,Y)] Roots[N,N]
    ∀[const owner X, const owner Y] {
    if (hit) {
        return { cached.before -> before, cached.after -> after }
    }
    return { fresh.before -> before, fresh.after -> after }
}
