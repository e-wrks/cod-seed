proc passD(action x:[view Roots[L,R] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in G) -> action[view Roots[L,R] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in G ∀[const owner G] { return x }
proc selectD(first:bool,action x:[view Roots[L,R] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in G,action y:[view Roots[L,R] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in G)
    -> action[view Roots[L,R] -> Roots[L,R] ∀[const owner L,const owner R]] with Parsing in G ∀[const owner G] {
    if (first) { return x }
    return y
}
proc passR(action x:[view Roots[L,R] -> Roots[R,L] ∀[const owner L,const owner R]] with Parsing in G) -> action[view Roots[L,R] -> Roots[R,L] ∀[const owner L,const owner R]] with Parsing in G ∀[const owner G] { return x }
proc selectR(first:bool,action x:[view Roots[L,R] -> Roots[R,L] ∀[const owner L,const owner R]] with Parsing in G,action y:[view Roots[L,R] -> Roots[R,L] ∀[const owner L,const owner R]] with Parsing in G)
    -> action[view Roots[L,R] -> Roots[R,L] ∀[const owner L,const owner R]] with Parsing in G ∀[const owner G] {
    if (first) { return x }
    return y
}
proc passP(action x:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S, owner P, owner N]] with Parsing in G) -> action[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S, owner P, owner N]] with Parsing in G ∀[const owner G] { return x }
proc selectP(first:bool,action x:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S, owner P, owner N]] with Parsing in G,action y:[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S, owner P, owner N]] with Parsing in G)
    -> action[view Context[S,P,N] -> Parsed[S,N] ∀[const owner S, owner P, owner N]] with Parsing in G ∀[const owner G] {
    if (first) { return x }
    return y
}
