proc requireY() -> void {
    mark(70:UInt64);
    expect_chunk(@live.run,@live.bytes,@live.issue,"y"):void
}
proc arm(action left:[-> bool] with Parsing in G,ref output:UInt64 in O,suffix:bool)
    -> void ∀[const owner G,const owner O] {
    val pending <- 88:UInt64;
    receive(left,pending);
    if (pending == 88) return;
    if (suffix && !continue_with(() => {{ requireY() }},@live.run,@live.issue)) return;
    (output <- pending):void
}
proc decorated(action left:[-> bool] with Parsing in G,action right:[-> bool] with Parsing in G,
    ref output:UInt64 in O,suffix:bool,rewind:bool) -> void ∀[const owner G,const owner O] {
    ordered_choice(() => {{
        if (rewind) {
            attempt(() => {{ arm(left,output,suffix) }},@live.run)
        } else { arm(left,output,suffix) }
    }},() => {{ receive(right,output) }},@live.run,@live.issue)
}
