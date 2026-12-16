#!/bin/bash
set -eu
ulimit -s 65536
python3 -B workloads/level-3/action-contracts/check.py "${1:?private compiler}" \
    Separate Reverse BadLocal Written Rebind Explicit Inferred ExplicitMixed InferredMixed ExplicitReverse InferredReverse \
    Move BadSlot WrongOwner UnusedGate UnusedReading DualGate DualReading Commit OuterInner LocalTrace PublishedTrace \
    LateSupply ShortSignature Scoped Alias Homonym Missingtrace Missingbuild Factory Union Alone Supplied Restored Lost \
    Literal0 Literal1 NoTieBreak0 NoTieBreak1 Closure0 Closure1 Alternate0 Alternate1 NeedsTrace0 NeedsTrace1 \
    OnlyParents0 OnlyParents1 Full Direct Adapters Silent
