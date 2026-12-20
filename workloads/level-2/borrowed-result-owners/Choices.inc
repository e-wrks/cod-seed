proc observe(first:bool, second:bool, view pair:Roots[X,Y]) -> void
    ∀[const owner X, const owner Y] {
    const ref a:const Tree in L = select(first, pair)
    const ref b:const Tree in R = select(second, pair)
    const ref kept = preferLongLived(first, pair)
    if (L is R) { behave @print(1) } else { behave @print(0) }
    if (a is b) { behave @print(1) } else { behave @print(0) }
    if (a is pair.before) { behave @print(1) } else { behave @print(0) }
    if (compare(first, second, pair)) { behave @print(1) } else { behave @print(0) }
    behave @print(kept.atom)
}
