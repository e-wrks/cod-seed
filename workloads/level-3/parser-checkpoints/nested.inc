    line(file, input, lines, run, issue);
    assert run.state.visible == 1:UInt64 && run.state.published == 1:UInt64;
    const ref preview = new_row(file);
    look_ahead(() => {{
        statement(file, input, lines, run, issue, preview);
        assert preview.kind == (Define:Kind) && run.state.visible == 2:UInt64
    }}, run);
    assert run.outcome == (EmptySuccess:ParseOutcome);
    assert run.state.visible == 1:UInt64 && run.state.offset == 13:UInt64;

    const ref inner = new_row(file);
    const ref use = new_row(file);
    const ref sibling = new_row(file);
    ordered_choice(
        () => {{
            attempt(() => {{
                attempt(() => {{ statement(file, input, lines, run, issue, inner) }}, run);
                assert inner.kind == (Define:Kind) && run.state.visible == 2:UInt64;
                statement(file, input, lines, run, issue, use);
                assert use.kind == (Parsed:Kind) && run.state.published == 3:UInt64;
                continue_with(() => {{ end_of_input(run, issue, input) }}, run, issue):void
            }}, run)
        }},
        () => {{
            assert run.state.offset == 13:UInt64 && run.state.visible == 1:UInt64;
            assert run.state.published == 1:UInt64;
            look_ahead(() => {{
                statement(file, input, lines, run, issue, sibling);
                assert sibling.kind == (Define:Kind)
            }}, run)
        }},
        run, issue);
    assert run.outcome == (EmptySuccess:ParseOutcome) && run.state.visible == 1:UInt64;
