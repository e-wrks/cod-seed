    # A real item that claims success without advancing cannot become a hole.
    if (run.state.offset == 2) {
        name_node(output, 2, 2)
        succeed(run)
        return
    }
