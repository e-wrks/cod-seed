proc preferLongLived(useCache:bool, view pair:Roots[X,Y])
    -> ref const Tree in X ∀[const owner X, const owner Y] {
    const ref a:const Tree in N = select(useCache, pair)
    if (N is X) return a
    return pair.before
}
