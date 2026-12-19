    const ref draft = new_row(file);
    attempt(() => {{
        statement(file, input, lines, run, issue, draft);
        assert draft.kind == (Define:Kind) && run.state.published == 1:UInt64;
        continue_with(() => {{ end_of_input(run, issue, input) }}, run, issue):void
    }}, run);
    assert run.outcome == (EmptyFailure:ParseOutcome);
    assert run.state.offset == 0:UInt64 && run.state.published == 0:UInt64;
    assert issue.offset == 13:UInt64;
