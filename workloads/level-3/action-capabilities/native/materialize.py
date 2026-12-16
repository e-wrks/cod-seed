"""Expand closed library methods. No inspection or translation of the client."""
from pathlib import Path
import re
import sys

here = Path(__file__).resolve().parent
root = Path(sys.argv[1])
def source(name):
    return (here / name).read_text()

def bind(name, left, right, a, b, mapper):
    terms = dict(BIND=name, POLICY=left, RESULT=right, A=a, B=b, MAPPER=mapper)
    return re.sub(r'\b(BIND|POLICY|RESULT|A|B|MAPPER)\b', lambda m: terms[m[0]], source("Bind.cod.in"))

methods = []
relay = 'using "monad" { Gate, Reading, Unit, (>>=) }\nusing symbol "std:io" @print\n'
for policy in ["Gate", "Reading"]:
    num = "Number" + policy
    methods += [bind("Keep"+policy, policy, policy, "bool", "bool", "Unit"),
                bind("Map"+policy, policy, num, "bool", "UInt64", "ToNumber"),
                bind("Back"+policy, num, policy, "UInt64", "bool", "ToBit")]
    relay += source("Twice.cod.in").replace("POLICY", policy)
if "--reverse" in sys.argv:
    methods.reverse()
library = "infix left 500 (>>=)\n" + source("Choice.cod") + "\n" + source("Unit.cod") + source("Number.cod")
(root/"lib/cod/monad/__modu__.cod").write_text(library + "".join(methods))
(root/"Relay.cod").write_text(relay)
(root/"Use.cod").write_text(source("Use.cod"))
