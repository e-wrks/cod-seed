"""Local inference, independent cap checks and expression boundaries."""
from pathlib import Path
import subprocess
import sys

tool, folder = sys.argv[1:]
app = Path(folder)
here = Path(__file__).parent
raw = (here / "Presentation.cod").read_text()
count = 0


def compare(name, code, answer=None, *, failure=None, at=None):
    global count
    src = app / (name + ".cod")
    src.write_text(code)
    provider = app / name
    provider.mkdir()
    assert (failure is None) != (answer is None)
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        args = [tool, mode, src]
        if mode == "--emit-c-provider":
            args.append(provider)
        case = subprocess.run(args, text=True, capture_output=True, timeout=30)
        count += 1
        if failure is not None:
            assert case.returncode > 0 and not case.stdout and not list(provider.iterdir()), case
            line = code.count("\n", 0, code.index(at)) + 1
            assert any(f"{src.name}:{line}:" in row and failure in row for row in case.stderr.splitlines()), case
        else:
            assert case.returncode == 0, case
            if mode == "--run":
                assert case.stdout.split() == answer.split(), case
            if mode == "--emit-c-provider":
                for file in ("cod_providers.h", "cod_providers.c"):
                    assert (provider / file).stat().st_size


def idle(source):
    return source.split("    action y")[0] + "}\ndemo();\n"


head = "action x with Price"
effect = "    effect @boost <- 2:UInt64\n"
for i, presentation in enumerate((head, "(Price) action x", "Price action x", "action:Price x")):
    code = raw.replace(head, presentation)
    if i == 1:
        code = code.replace("make region {}", "make region {};")
    compare(f"Present{i}", code, "42")
    compare(f"Cold{i}", idle(code), "")
    compare(f"Silent{i}", code.replace(" + @boost", "").replace(effect, ""),
            failure="symbol supply is unproved", at="demo();")
    ambient = idle(code).replace("    " + presentation, effect + "    " + presentation.replace("Price", "Quiet"))
    if i == 1:
        ambient = ambient.replace("2:UInt64\n", "2:UInt64;\n")
    compare(f"Narrow{i}", ambient, failure="outside the declared cap", at=presentation.replace("Price", "Quiet"))
    conflict = code.replace("action y =", "action y with Other =").replace("behave @print(y())", "")
    compare(f"Conflict{i}", conflict, failure="code 2", at="action y")
    other = "const proc Item.(())(v:UInt64) -> UInt64 { return v }\n"
    compare(f"Ambiguous{i}", idle(code).replace("proc demo", other + "proc demo"),
            failure="code 186", at=presentation)
    for j, gap in enumerate((" ", "\n    ", " # line\n    ", "\t")):
        spelling = gap.join(presentation.replace(":", " : ").split())
        compare(f"Trivia{i}_{j}", code.replace(presentation, spelling), "42")

compare("Written", raw.replace(head, "action x:[-> UInt64] with Price in g"), "42")
compare("Same", raw.replace("action y =", "action y with Price ="), "42")
compare("Another", raw.replace(head, "action x with Other").replace(" + @boost", ""), "40")
compare("Withdrawn", raw.replace(effect, ""), failure="symbol supply is unproved", at="demo();")
compare("Unchosen", idle(raw).replace(head, "action x").replace(" + @boost", ""),
        failure="code 2", at="action x")
compare("Chained", raw.replace("action y = x", "action saved = x\n    action y = saved"), "42")
compare("Unsigned", raw.replace("Item(40)", "Item(-1)"), failure="outside", at="action x")
compare("Symbol", raw.replace("2:UInt64", "2"), failure="code 2", at="effect @boost")

ordinary = raw.replace("proc demo", "proc mark(n:UInt64) -> void { behave @print(n) }\nproc demo")
for i, gap in enumerate(("", " ", "\n    ", " # comment\n    ", "\t")):
    code = ordinary.replace("action y", f"val Parsing <- 48:UInt64\n    mark{gap}(Parsing) action y")
    compare(f"Postfix{i}", code, "48 42")
    compare(f"Grouped{i}", code.replace(f"mark{gap}(Parsing)", f"mark{gap}((Parsing))"), "48 42")
    if gap:
        code = ordinary.replace("action y", f"val Parsing <- 48:UInt64\n    val last <- Parsing{gap}action y")
        compare(f"Operand{i}", code.replace(effect, "    mark(last)\n" + effect), "48 42")
        compare(f"Owner{i}", raw.replace("\n    action y", gap + "action y"), "42")
        compare(f"Cast{i}", ordinary.replace("action y", f"val action <- 48:UInt64\n    mark(action{gap}:{gap}UInt64) action y"), "48 42")

# All three presentations use the same silent invocation declaration.
# Quiet can run immediately. Price and Other must wait for the installation.
silent = raw.replace(" + @boost", "").replace("    action y = x", """    action y with Other = make Item(40) in g
    action z with Quiet = make Item(40) in g
    behave @print(z())""")
compare("SilentThree", silent.replace("    behave @print(y())", "    behave @print(x())\n    behave @print(y())"),
        "40 40 40")
named = raw.replace(head + " = make Item(40) in g", "const ref item = make Item(40) in g\n    " + head + " = item")
compare("Named", named, failure="outside the supported compiler profile", at=head)
compare("TypedNamed", named.replace(head, "action x:[-> UInt64] with Price in g"), "42")

callbacks = (here / "Callbacks.cod").read_text()
compare("Callbacks", callbacks, "1 2 3 4 5 6 10 1 2 3 6 41")

# A defer in a single-brace supplier registers in the supplier's scope.
# The helper's cleanup (6) runs before that registration (8). The same
# call with double braces returns locally and still visits 5.
arguments = "parameter(1) -> b, parameter(2) -> a"
body = "{ defer { behave @print(8) }; return 41:UInt64 }"
original = f"apply({arguments}) {{ return 41:UInt64 }}"
assert callbacks.count(original) == 1
for name, call in [("Trailing", f"apply({arguments}) {body}"),
                   ("Inline", f"apply(() => {body}, {arguments})")]:
    code = callbacks.replace(original, call)
    compare(name, code, "1 2 3 4 5 6 10 1 2 3 6 8 41")
    obj = app / (name + ".o")
    subprocess.run([tool, app / (name + ".cod"), obj], check=True, timeout=30)
    symbols = subprocess.check_output(["nm", "-g", obj], text=True).splitlines()
    runtime = sorted(row.split()[-2:] for row in symbols if "cod_lang_" in row)
    assert runtime == [["T", "cod_lang_exception_site"], ["U", "cod_lang_defer_allocate"],
                       ["U", "cod_lang_defer_free"]], runtime
    print(name, obj.stat().st_size, "bytes, standalone defer with one context hook")
    compare(name + "Wrong", code.replace(call, call.replace("parameter(1)", "true")),
            failure="code 2", at="true -> b")
    held = code.replace("proc outward() -> UInt64 {", "proc outward() -> UInt64 {\n    val pending <- 41:UInt64")
    held = held.replace("behave @print(8)", "pending <- 9; behave @print(pending)").replace("return 41:UInt64", "return pending")
    compare(name + "Held", held, "1 2 3 4 5 6 10 1 2 3 6 9 41")
    twice = code.replace("return 41:UInt64", "defer { behave @print(9) }; return 41:UInt64")
    compare(name + "Twice", twice, "1 2 3 4 5 6 10 1 2 3 6 9 8 41")

prepare = here.parents[1] / "level-2/nominal-layouts/Prepare.cod"
compare("Prepare", prepare.read_text().replace("where [", "∀["), "1 41 0 2 41 8 3 2 41 7 3 9 37")
numbers = (here / "Numbers.cod").read_text()
compare("Numbers", numbers, "8 64 64 3")
compare("Tie", numbers.replace("1:UInt64", "1"), failure="ambiguous", at="amount(1)")
compare("Brand", numbers.replace("3:Limit", "3"), failure="brand requires", at="check(3)")
print(count, "presentation, callback, placement and numeric checks")
