proc pass(saved:UInt64, root:const Tree in N, view item:Parsed[S,N],ref node:Tree in N) -> UInt64 ∀[owner N,const owner S] {
    defer {
        item.past <- 7:UInt64;
        revise(node)
    }
    effect return scoreParts(saved,root)
}
proc probe(view it:Context[S,P,N]) -> UInt64 ∀[const owner S, owner P, owner N] {
    view item := readOne(it);
    return pass(item.past,item.root,item,it.node)
}
