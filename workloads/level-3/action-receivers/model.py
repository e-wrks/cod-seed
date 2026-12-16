"""Counterfactual result interfaces only. This never writes or compiles CoD."""
from dataclasses import dataclass, replace


@dataclass(frozen=True)
class Action:
    receiver: object
    result: str = "bool"
    incoming: frozenset = frozenset({"reader"})
    owner: str = "G"


def proves(receiver, family):
    if isinstance(receiver, tuple):
        kind, *inputs = receiver
        return kind in ("Choice", "Map") and all(proves(x, family) for x in inputs)
    # Rule requires a visible conditional implementation for every such
    # receiver. An unrelated base or a private implementation cannot help.
    visible = {"parser": {"Count", "Step", "Rule"}, "predicate": {"Test"}}
    return receiver in visible[family]


def construct(left, right, *, public="concrete", broad=False):
    if left.owner != right.owner or left.result != right.result:
        return "incompatible"
    candidates = []
    if proves(left.receiver, "parser") and proves(right.receiver, "parser"):
        candidates.append("checkpoint")
    if left.result == "bool" and (broad or (proves(left.receiver, "predicate")
                                          and proves(right.receiver, "predicate"))):
        candidates.append("retry")
    if len(candidates) != 1:
        return "overlap" if candidates else "missing"
    receiver = ("Choice", left.receiver, right.receiver)
    if public == "callable":
        receiver = None
    if public == "rule":
        receiver = "Rule"
    return candidates[0], replace(left, receiver=receiver, incoming=left.incoming | right.incoming)


def size(receiver):
    return 1 if not isinstance(receiver, tuple) else 1 + sum(map(size, receiver[1:]))


p, q = Action("Step"), Action("Test")
assert construct(p, p)[0] == "checkpoint" and construct(q, q)[0] == "retry"
assert construct(q, p) == "missing"
# These policies overlap before any ranking. A catch-all in the ordinary
# tier can also prevent a rule in the fallback tier from ever being used.
assert construct(p, p, broad=True) == "overlap"
assert construct(p, replace(p, owner="H")) == "incompatible"
count = Action("Count", "UInt64")
assert construct(count, p) == "incompatible"
mapped = Action(("Map", count.receiver), incoming=frozenset({"reader", "print"}))
policy, pair = construct(mapped, p)
assert policy == "checkpoint" and pair.incoming == mapped.incoming
assert construct(p, Action(("Map", "Unknown"))) == "missing"
assert construct(p, construct(p, p, public="callable")[1]) == "missing"
assert construct(p, construct(p, p, public="rule")[1])[0] == "checkpoint"
assert construct(p, Action("Unrelated")) == "missing"
assert construct(construct(p, p)[1], construct(p, p)[1])[0] == "checkpoint"

for public in ["concrete", "rule"]:
    current = p
    for leaves in range(2, 33):
        _, current = construct(current, p, public=public)
        if leaves in (2, 3, 4, 32):
            print(public, leaves, size(current.receiver))
