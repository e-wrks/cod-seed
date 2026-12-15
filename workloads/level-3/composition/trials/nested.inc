    # The active outer action must resume after a nested exception
    # and a nested ordinary rejection, each with its own parsing region.
    assert size != 1:UInt64;
    if (size == 0:UInt64) {
        val caught <- false;
        try { trial("1:x", 3) }
        catch (failed:const AssertionFailedError) { (caught <- true):void };
        assert caught;
        trial("2:x", 3)
    };
