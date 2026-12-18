export here symbol @reject() -> ⊥;

export proc guard(here step() -> void) -> bool {
    effect @reject = () => { return false };
    step();
    return true
}
proc propagate() -> void {
    if (@active.run.outcome == (EmptyFailure:ParseOutcome) ||
        @active.run.outcome == (ConsumedFailure:ParseOutcome)) { behave @reject() }
}
export proc combine(here first() -> void, here next() -> void) -> void {
    ordered_choice(() => {{ guard(() => {{ first() }}):void }},
                   () => {{ guard(() => {{ next() }}):void }}, @active.run, @active.issue);
    propagate()
}
export proc advance(here first() -> void, here next() -> void) -> void {
    guard(() => {{ first() }}):void;
    continue_with(() => {{ guard(() => {{ next() }}):void }}, @active.run, @active.issue):void;
    propagate()
}
