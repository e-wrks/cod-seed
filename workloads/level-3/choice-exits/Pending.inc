here symbol @reject() -> ⊥;
array Small[UInt64]:UInt64

proc first() -> void {
    behave @print(10:UInt64);
    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"x")) { behave @reject() }
}
proc guarded() -> bool {
    effect @reject = () => { return false };
    first();
    return true
}
proc right() -> UInt64 {
    behave @print(20:UInt64);
    if (@live.mode == 1 || @live.mode == 3) {
        assert expect_chunk(@live.run,@live.bytes,@live.issue,"z")
    } else { succeed(@live.run) };
    return 0:UInt64
}
proc finish() -> void {
    if (@live.mode >= 2) {
        const ref one = make Small(1:UInt64,0:UInt64);
        one[1:UInt64]:void
    }
}
# A fresh entry, one ordinary token failure and a hint-free right success.
proc merge(ref session:ParseSession in P,ref saved:const Diagnostic in P) -> void ∀[owner P] {
    if (session.outcome == (EmptySuccess:ParseOutcome) && saved.offset == session.state.offset) {
        session.continuation = saved.expected;
        (session.hints.offset <- saved.offset):void
    }
}
proc choose(tail:bool) -> UInt64 {
    val start <- @live.run.state.offset;
    if (guarded()) return 0:UInt64;
    if (@live.run.outcome != (EmptyFailure:ParseOutcome)) { behave @reject() };
    const ref saved = @live.issue.snapshot_failure();
    @live.run.restore_choice_entry(start);
    return retry(tail,@live.run,saved)
}
proc retry(tail:bool,ref session:ParseSession in P,ref saved:const Diagnostic in P)
    -> UInt64 ∀[owner P] {
    defer { finish() };
    defer {
        if returning { behave @print(11:UInt64) };
        if returning () {
            behave @print(12:UInt64);
            merge(session,saved)
        }
    };
    if (tail) { effect return right() };
    return right()
}
proc sample(tail:bool,mode:UInt64) -> void {
    own region p:ParseRun <- fresh_run(64:UInt64);
    const ref input = make SourceBytes(1:UInt64,122:UInt8);
    view ctx := context(input,p.session,p.issue,mode);
    effect @live = ctx;
    effect @reject = () => { return };
    val pending <- 41:UInt64;
    try { (pending <- choose(tail)):void }
    catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);
    behave @print(p.session.state.offset);
    if (mode >= 2) return;
    continue_with(() => {{
        expect_chunk(@live.run,@live.bytes,@live.issue,"y"):void
    }},p.session,p.issue):void;
    expected(p.issue)
}
proc compare() -> void {
    for (i in 0:UInt64 .. 4:UInt64) {
        sample(false,i);
        sample(true,i)
    }
}
compare();
