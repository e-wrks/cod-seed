    with_recovery(() => {{ next() }},(before) => {{
        expected(before);
        if (@live.run.state.offset == 0) {
            assert expect_chunk(@live.run,@live.bytes,@live.issue,"z")
        } else { succeed(@live.run) }
    }},p.session,p.issue);
    behave @print(p.session.state.offset);
    behave @print((p.session.outcome:UInt8):UInt64);
    expected(p.issue)
}
proc next() -> void {
    continue_with(() => {{
        expect_chunk(@live.run,@live.bytes,@live.issue,"y"):void
    }},@live.run,@live.issue):void
}
