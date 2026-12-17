export func fee(a:const UInt64 in R, b:const UInt64 in R, tier:bool) -> UInt64 where [const owner R] {
    return a + b
}
