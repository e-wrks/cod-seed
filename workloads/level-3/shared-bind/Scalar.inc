# Losing control. Preserve consumption across a successful next step
# while passing both scalar placeholders unconditionally.
export proc advance(here first() -> void, here next() -> void) -> void {
    first();
    val prior <- @active.run.outcome;
    next();
    if (prior == (ConsumedSuccess:ParseOutcome) || prior == (ConsumedFailure:ParseOutcome)) {
        if (@active.run.outcome == (EmptyFailure:ParseOutcome)) {
            (@active.run.outcome <- ConsumedFailure:ParseOutcome):void
        } else {
            if (@active.run.outcome == (EmptySuccess:ParseOutcome)) {
                (@active.run.outcome <- ConsumedSuccess:ParseOutcome):void
            }
        }
    }
}
