proc guardedStep(here step() -> void, ref session:ParseSession in P) -> void ∀[const owner P] {
    val prior <- session.outcome;
    defer {
        if returning {} else { (session.outcome <- prior):void }
    };
    succeed(session);
    guard(() => {{ step() }}):void
}
