"""Single edits to the working reader. Refuse a host link error as proof."""
from pathlib import Path
import subprocess
import sys

tool, folder = sys.argv[1:]
app = Path(folder)
source = (Path(__file__).parent / "Reader.cod").read_text()
missing = """using "pcl/Boundary.cod" keyword
using symbol "pcl/Boundary.cod" @reject
proc missing() -> void {
    effect @reject = () => { return }
    keyword("note")
}
missing();
"""
root = "plan = make Plan in g { read = rule }"
owner = "own region grammar:Grammar <- prepare_grammar(65535)"
cases = [
    ("MissingPlan", root, "", "make region g:Grammar", "missing a root initializer"),
    ("WrongPlan", root, "plan = make InlineFrame(limit) in g", "make region g:Grammar", "code 2"),
    ("UnknownRoot", root, "other = make Plan in g { read = rule }", "other = make", "no such initializer field"),
    ("ReadonlyPlan", owner, owner + "\n    grammar.plan.read = grammar.plan.read", "grammar.plan.read =", "code 7"),
    ("BinderScope", owner, owner + "\n    Parsing::action escaped = make InlineFrame(1) in g",
     "make InlineFrame(1)", "name binding failed"),
    ("ProductLocal", root, "plan = make Plan in g { Parsing::action extra = make Body(false) in g; read = rule }",
     "Parsing::action extra", "ordinary construction"),
    ("Context", source, missing, "missing();", "symbol supply is unproved"),
    ("NoReject", "    effect @reject = () => { return }", "", "check(\"", "::@reject"),
    ("Span", "identifier(@draft.name, name)", "identifier(word, name)", "identifier(word", "code 2"),
    ("Text", "keyword(word)", "keyword(1)", "keyword(1", "immutable String"),
    ("Bind", "noteLength >>= message", "noteLength >>= reference", "action note =", "code 2"),
    ("Choice", "(noteLength >>= message) <&> isEmpty", "noteLength >>= message", "action rule =", "code 2"),
    ("Cross", "parse(target)", "parse(target) where [S, N, P]", "parse(target)", "code 6"),
    ("Unknown", "parse(target)", "parse(target) where [S -> G]", "parse(target)", "no parameter with this label"),
    ("Stale", "parse(target)", "parse(target) where [N -> P]", "parse(target)", "code 6"),
    ("Placement", owner, "Parsing::action invalid = make InlineFrame(65535) in S\n    " + owner,
     "make InlineFrame(65535)", "const owner cannot supply"),
    ("Range", "prepare_grammar(65535)", "prepare_grammar(-1)", "prepare_grammar(-1)", "outside"),
    ("Unanchored", "{ 2:UInt64 } else", "{ 2 } else", "behave @print(if", "code 4"),
    ("EmptyCtor", "make Note in g {}", "make Note() in g", "make Note()", "ordinary construction"),
    ("Escape", "input -> input, root -> root", "input -> input, scratch -> root", "scratch -> root", "code 5"),
]
for leaf in ("noteLength", "frameLength", "message", "payload", "isEmpty", "reference", "copy", "route"):
    cases.append(("Bare" + leaf, f"Parsing::action {leaf}", f"action {leaf}", f"action {leaf} =", "code 2"))
for name, old, new, marker, reason in cases:
    assert source.count(old) == 1, old
    code = source.replace(old, new)
    if name == "EmptyCtor":
        code = code.replace("data Note <: Parsing {}", "data Note <: Parsing {}\nfunc Note() {}")
    if name == "Bind":
        code = code.replace('check("changes', 'func later() -> UInt64 { return (2:Int64) }\ncheck("changes')
    line = code.count("\n", 0, code.index(marker)) + 1
    path = app / (name + ".cod")
    path.write_text(code)
    output = app / name
    output.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        command = [tool, mode, path]
        if mode == "--emit-c-provider":
            command.append(output)
        run = subprocess.run(command, capture_output=True, text=True, timeout=60)
        assert run.returncode > 0 and not run.stdout, (name, mode, run)
        errors = run.stderr.splitlines()
        assert any(f"{path.name}:{line}:" in row and reason in row for row in errors), (name, mode, errors)
        if name == "Bind" and mode != "--run":
            assert "return expects UInt64, got Int64" in run.stderr, errors
        assert not list(output.iterdir()), name
    print(name, line, reason)
