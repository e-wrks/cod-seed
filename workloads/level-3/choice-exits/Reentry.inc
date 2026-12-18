proc interrupt() -> void {
    own region other:ParseRun <- fresh_run(64:UInt64);
    const ref input = make SourceBytes(1:UInt64,122:UInt8);
    view inner := context(input,other.session,other.issue,74:UInt64);
    effect @live = inner;
    during(() => {{ assert @live.mode != 74 }},other.session,other.issue)
}
proc again() -> void {
    own region other:Arena <- make region {};
    action a:[-> UInt64] with Parsing throwing Syntax in other = make First in other { n <- 18:UInt64 };
    action b:[-> UInt64] with Parsing throwing Build in other = make Second in other { n <- 44:UInt64 };
    action pair = a <|> b;
    trial(pair,2:UInt64);
    try { interrupt() } catch (bad:const AssertionFailedError) { behave @print(@live.mode) };
    assert @live.mode == 9 && @live.run.state.offset == 0
}
