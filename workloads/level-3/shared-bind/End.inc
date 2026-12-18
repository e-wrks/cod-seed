data End <: Parsing { yes:bool }
proc requireY(v:bool) -> bool {
    mark(70:UInt64);
    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"y")) { behave @reject() };
    return v
}
const proc End.(())(v:bool) -> bool { return requireY(v) }
