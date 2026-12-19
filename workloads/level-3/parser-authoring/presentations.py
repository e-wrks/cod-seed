"""Source alternatives and independent witnesses for the private local reader."""
from pathlib import Path
import re
import subprocess
import sys

tool, folder = sys.argv[1:]
app = Path(folder)
here = Path(__file__).parent
reader = (here / "Reader.cod").read_text()
binding = re.compile(r"\n    action (\w+) with Parsing =")
assert len(binding.findall(reader)) == 9


def prefix(name, separator=""):
    return binding.sub(rf"{separator}\n    {name} \1 =", reader)


def write(name, source):
    path = app / (name + ".cod")
    path.write_text(source)
    return path


write("Qualified", prefix("Parsing action"))
write("Parenthesized", prefix("(Parsing) action", ";"))
write("Colon", prefix("action:Parsing"))
write("DirectView", reader.replace("action parse with Parsing", "action parse"))
write("Ordered", reader.replace("parse(target)", "parse(target) where [S, P, N]"))
write("Forward", reader.replace("    action countedFrame = frameLength", """    action saved = frameLength
    action again = saved
    action countedFrame = again"""))

# Undo one separator at a time. Each opening parenthesis can continue
# the preceding expression. Neither a newline nor a comment can end it.
for i, match in enumerate(binding.finditer(reader)):
    source = reader[:match.start()] + binding.sub(r"\n    (Parsing) action \1 =", reader[match.start():], count=1)
    path = write(f"MissingSeparator{i}", source)
    result = subprocess.run([tool, "--check-declarations", path], capture_output=True, text=True, timeout=60)
    line = reader.count("\n", 0, match.start()) + 1
    assert result.returncode > 0 and f"{path.name}:{line}:" in result.stderr, result
print("Nine individual separator omissions diagnosed on preceding expressions")
