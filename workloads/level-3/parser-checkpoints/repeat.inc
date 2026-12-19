    # Run both strict loops before retrying with line recovery.
    attempt(() => {{
        repeat_to_end(() => {{
            const ref row = new_row(file);
            statement(file, input, lines, run, issue, row)
        }}, input, run, issue);
        assert run.outcome == (ConsumedFailure:ParseOutcome);
        assert run.state.visible == 1:UInt64 && run.state.published == 1:UInt64;
        assert run.state.offset == 27:UInt64 && issue.offset == 27:UInt64
    }}, run);
    assert run.state.visible == 0:UInt64;
    attempt(() => {{
        repeat_until(
            () => {{ end_of_input(run, issue, input) }},
            () => {{
                const ref row = new_row(file);
                statement(file, input, lines, run, issue, row)
            }}, input, run, issue);
        assert run.outcome == (ConsumedFailure:ParseOutcome);
        assert run.state.visible == 1:UInt64 && run.state.published == 1:UInt64;
        assert run.state.offset == 27:UInt64 && issue.offset == 27:UInt64
    }}, run);
    assert run.state.visible == 0:UInt64 && run.state.offset == 0:UInt64;
