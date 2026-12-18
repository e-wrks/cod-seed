export proc rewound(here first() -> void, here next() -> void) -> void {
    attempt(() => {{
        guard(() => {{ advance(() => {{ first() }},() => {{ next() }}) }}):void
    }},@active.run);
    propagate()
}
