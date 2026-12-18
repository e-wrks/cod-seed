data Bit <: Parsing { bit:bool }
proc read(bit:bool) -> bool {
    if (bit) { behave @print(20:UInt64) } else { behave @print(10:UInt64) };
    if (@live.mode == 1 && !bit) {
        expect_chunk(@live.run,@live.bytes,@live.issue,"x"):void
    } else { succeed(@live.run) };
    return bit
}
const proc Bit.(())() -> bool { return read(self.bit) }
proc flags(mode:UInt64) -> void {
    own region g:Arena <- make region {};
    action a:[-> bool] with Parsing in g = make Bit in g { bit <- false };
    action b:[-> bool] with Parsing in g = make Bit in g { bit <- true };
    action both = a <|> b;
    own region p:ParseRun <- fresh_run(64:UInt64);
    const ref input = make SourceBytes(1:UInt64,122:UInt8);
    view ctx := context(input,p.session,p.issue,mode);
    effect @live = ctx;
    val answer <- true;
    during(() => {{ (answer <- both()):void }},p.session,p.issue);
    assert p.session.outcome == (EmptySuccess:ParseOutcome);
    if (answer) { behave @print(1:UInt64) } else { behave @print(0:UInt64) }
}
flags(0:UInt64);
flags(1:UInt64);
