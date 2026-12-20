    # A real item that claims success without advancing cannot become a hole.
    if (offset() == 2) {
        const ref stuck = make Name in N { first <- 2; past <- 2 };
        (output.node = stuck):void
        token("")
        return
    }
