    # Keep one accepted definition and one earlier recovered slot.
    line(file, input, lines, run, issue)
    line(file, input, lines, run, issue)
    val start <- run.state.offset
    assert run.state.registered == 1 && run.state.visible == 1:GrammarMark
    ordered_choice(
        () => {{
            statement(file, input, lines, run, issue, new_row(file))
            assert run.state.registered == 3 && run.state.published == 3
            continue_with(() => {{ end_of_input(run, issue, input) }}, run, issue):void
            assert run.outcome == (ConsumedFailure:ParseOutcome)
        }},
        () => {{
            assert run.state.offset == start && run.state.visible == 1:GrammarMark
            assert run.state.registered == 1 && run.state.published == 2
            line(file, input, lines, run, issue)
        }}, run, issue)
    assert run.state.registered == 3 && run.state.published == 3
