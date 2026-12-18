proc leaf(hit:bool, ref cached:Tree in O) -> ref const Tree in O ∀[owner O] {
    if (hit) { return cached }
    const ref fresh = make Tree in O {
        next = null
        atom <- cached.atom
    }
    return fresh
}
