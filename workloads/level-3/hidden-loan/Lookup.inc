proc lookup(useLeft:bool, hit:bool, ref left:Tree in X, ref right:Tree in Y)
    -> [const owner N within (X,Y)] ref const Tree in N ∀[owner X, owner Y] {
    if (useLeft) { return leaf(hit, left) }
    return leaf(hit, right)
}
