region Input {}
array Growth[UInt64]:UInt8

func mark(ref current:UInt64 in O, ref count:UInt64 in C) -> ref const UInt64 in O where [const owner O, const owner C] {
    assert count == 0;
    count <- 1:UInt64;
    return current
}

func advance(ref current:UInt64 in O, ref other:UInt64 in O, ref count:UInt64 in C)
    -> ref const UInt64 in O where [owner O, const owner C] {
    assert count == 1;
    count <- 2:UInt64;
    const ref growth = make Growth(1048576:UInt64, 17:UInt8) in O;
    assert growth[17:UInt64] == 17:UInt8;
    current <- 41:UInt64;
    return other
}

func read(width:UInt64) -> UInt64 {
    own region input:Input <- make region(128:UInt64 -> capacity_hint, width -> ptr_bits) {};
    const ref first = make UInt64 in input { 17:UInt64 };
    const ref last = make UInt64 in input { 31:UInt64 };
    val count <- 0:UInt64;
    val result <- fee(mark(first,count) -> b, advance(first,last,count) -> a, 1:UInt8 -> tier) where [input -> U];
    assert count == 2;
    return result
}
