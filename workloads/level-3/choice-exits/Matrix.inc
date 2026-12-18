proc step(kind:UInt64,token:const String in T) -> UInt64 ∀[const owner T] {
    if (kind == 0) {
        expect_chunk(@live.run,@live.bytes,@live.issue,token):void
    } else {
        if (kind == 2) { succeed(@live.run) }
        else {
            assert expect_chunk(@live.run,@live.bytes,@live.issue,"z");
            if (kind == 1) {
                continue_with(() => {{
                    expect_chunk(@live.run,@live.bytes,@live.issue,token):void
                }},@live.run,@live.issue):void
            }
        }
    };
    return 0:UInt64
}
proc runFirst(n:UInt64) -> UInt64 throws Syntax {
    behave @print(10:UInt64 + @live.run.state.offset);
    defer { behave @print(15:UInt64) };
    val kind <- @live.mode / 25:UInt64;
    if (kind == 4) { throw Syntax { n <- n } };
    return step(kind,"x")
}
const proc First.(())() -> UInt64 throwing Syntax { return runFirst(self.n) }
proc runSecond(n:UInt64) -> UInt64 throws Build {
    behave @print(20:UInt64 + @live.run.state.offset);
    defer { behave @print(25:UInt64) };
    val kind <- @live.mode / 5:UInt64 % 5:UInt64;
    if (kind == 4) { throw Build { n <- n } };
    return step(kind,"w")
}
const proc Second.(())() -> UInt64 throwing Build { return runSecond(self.n) }
proc runLast(n:UInt64) -> UInt64 throws Syntax {
    behave @print(30:UInt64 + @live.run.state.offset);
    defer { behave @print(35:UInt64) };
    val kind <- @live.mode % 5:UInt64;
    if (kind == 4) { throw Syntax { n <- n } };
    return step(kind,"q")
}
const proc Last.(())() -> UInt64 throwing Syntax { return runLast(self.n) }
