proc ignore(action plan:[-> action[-> A] throwing X from F in G] throwing Y from H in G)
    -> UInt64 where [A, X, Y, F, H, const owner G] {
    return 7:UInt64
}

proc keep(action plan:[-> action[-> A] throwing X from F in G] throwing Y from H in G)
    -> action[-> action[-> A] throwing X from F in G] throwing Y from H in G where [A, X, Y, F, H, const owner G] {
    return plan
}
