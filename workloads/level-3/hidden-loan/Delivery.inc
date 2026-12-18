view Delivery[owner L,owner R] {
    val side:bool,
    const ref a:const Tree in L,
    const ref b:const Tree in R,
}
func pack(side:bool,a:const Tree in L,b:const Tree in R) -> Delivery[L,R] ∀[const owner L,const owner R] {
    return { side -> side, a -> a, b -> b }
}
