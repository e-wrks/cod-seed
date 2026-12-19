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


head = "Price::action x"
effect = "    effect @boost <- 2:UInt64\n"
compare("Present", raw, "42")
compare("Cold", idle(raw), "")
compare("Silent", raw.replace(" + @boost", "").replace(effect, ""),
        failure="symbol supply is unproved", at="demo();")
ambient = idle(raw).replace("    " + head, effect + "    Quiet::action x")
compare("Narrow", ambient, failure="outside the declared cap", at="Quiet::action")
conflict = raw.replace("action y =", "Other::action y =").replace("behave @print(y())", "")
compare("Conflict", conflict, failure="code 2", at="Other::action")
other = "const proc Item.(())(v:UInt64) -> UInt64 { return v }\n"
compare("Ambiguous", idle(raw).replace("proc demo", other + "proc demo"),
        failure="code 186", at=head)

for i, gap in enumerate((" ", "\n    ", " # line\n    ", "\t")):
    spelling = gap.join(("Price", "::", "action", "x", "="))
    code = raw.replace(head + " =", spelling).replace("action y =", "Price::action y =")
    compare(f"Trivia{i}", code, "42")
    compare(f"Adjacent{i}", raw.replace("\n    action y =", gap + "Price::action y ="), "42")

compare("Written", raw.replace(head, "action x:[-> UInt64] with Price in g"), "42")
compare("Same", raw.replace("action y =", "Price::action y ="), "42")
compare("Another", raw.replace(head, "Other::action x").replace(" + @boost", ""), "40")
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
silent = raw.replace(" + @boost", "").replace("    action y = x", """    Other::action y = make Item(40) in g
    Quiet::action z = make Item(40) in g
    behave @print(z())""")
compare("SilentThree", silent.replace("    behave @print(y())", "    behave @print(x())\n    behave @print(y())"),
        "40 40 40")
named = raw.replace(head + " = make Item(40) in g", "const ref item = make Item(40) in g\n    " + head + " = item")
compare("Named", named, failure="outside the supported compiler profile", at=head)
compare("TypedNamed", named.replace(head, "action x:[-> UInt64] with Price in g"), "42")

# A local cap and an imported empty cap both work on a full signature.
# Copying that imported action still reaches the same specialization
# limit with and without the explicit presentation.
(app / "Free.cod").write_text("export cap Free;\n")
full = raw.replace(" + @boost", "").replace(effect, "").replace(head, "action x:[-> UInt64] with Free in g")
local = "cap Free;\n" + full
published = 'using "./Free.cod" Free\n' + full
compare("LocalCopy", local.replace("action y", "Free::action y"), "40")
compare("ImportedDirect", published.replace("    action y = x\n", "").replace("print(y())", "print(x())"), "40")
for i, binding in enumerate(("action y", "Free::action y")):
    compare(f"ImportedCopy{i}", published.replace("action y", binding),
            failure="generic call instantiation", at=binding)

# A qualified operation keeps its call syntax, even when a local
# presentation starts immediately after it with the same qualifier.
relay = (here / "Relay.cod").read_text()
compare("Relay", relay, "19 42 78 42")
compare("ThroughResult", relay.replace("M::action current = p", "M::action current = keep(p)"),
        "19 42 78 42")
compare("Repeated", relay.replace("    return saved", "    M::action fresh = saved\n    return fresh"),
        "19 42 78 42")
compare("OnReturn", relay.replace("action first", "Price::action first").replace("action second", "Other::action second"),
        "19 42 78 42")
compare("RelayNamed", relay.replace("[Other, g]", "[g -> G, Other -> M]"), "19 42 78 42")
compare("RelayCold", relay.split("    effect Price::@boost")[0] + "}\ndemo();\n", "19")
compare("RelayMember", relay.replace("@boost", "@action"), "19 42 78 42")
compare("RelayMissing", relay.replace("    effect Price::@boost <- 2:UInt64\n", ""),
        failure="symbol supply is unproved", at="demo();")
# Isolate the invocation in read. No direct call can require the
# symbol here, and the declared ceiling still covers a silent method.
one = relay.split("    Other::action y")[0] + """    action first = keep(keep(x));
    behave @print(read(first))
}
demo();
"""
compare("SilentRead", one.replace(" + Rate::@boost", ""), failure="symbol supply is unproved", at="demo();")
expired = one.replace("    behave @print(read(first))", """    {{
        effect Rate::@boost <- 2:UInt64
        behave @print(read(first))
    }};
    behave @print(read(first))""")
compare("Expired", expired, failure="symbol supply is unproved", at="demo();")
compare("RelayWrong", relay.replace("[Other, g]", "[Price, g]"),
        failure="same cap", at="keep(y)")
split = relay.replace("    action second", "    own region wrong:Shop <- make region {}\n    action second")
compare("RelaySplit", split.replace("[Other, g]", "[Other, wrong]"), failure="code 6", at="keep(y)")
unused = relay.split("proc demo")[0] + "behave @print(0);\n"
compare("RelayConflict", unused.replace("M::action saved", "Other::action saved"),
        failure="code 2", at="Other::action saved")
compare("RelayUnknown", unused.replace("M::action current", "N::action current"),
        failure="name binding failed", at="N::action")
pair = relay.split("proc demo")[0] + """proc pair(action left:[-> UInt64] with M in G, action right:[-> UInt64] with N in G)
    -> UInt64 ∀[cap M, cap N, const owner G] {
    M::action first = left
    N::action last = right
    return 41
}
behave @print(0);
"""
compare("DistinctRoles", pair, "0")
compare("CrossedRole", pair.replace("N::action last", "M::action last"),
        failure="code 2", at="M::action last")

nominal = raw.replace("data Item {", "type Parsing;\nproc Parsing::action() -> void { behave @print(19) }\n"
                      "data Item <: Parsing {")
for i, gap in enumerate((" ", " # same qualifier\n    ", "\n    ", "; ")):
    call = "Parsing :: action()" + gap + "Parsing::action x"
    compare(f"SameQualifier{i}", nominal.replace(head, call), "19 42")
    compare(f"AfterQualifier{i}", relay.replace("    effect Price::", "    Parsing::action()" + gap + "effect Price::"),
            "19 19 42 78 42")

compare("NoType", raw.replace(head, "Item::action x"), failure="name binding failed", at="Item::action")
compare("NoSpaceInside", raw.replace(head, "Price : : action x"), failure="source read failed", at="Price : :")
compare("Mixed", raw.replace(head, "Price::action x:[-> UInt64] with Price in g"),
        failure="source read failed", at="Price::action x:")

# Use an established, compatible action on the right. A failure merely
# because a raw receiver lacks a presentation would miss a silent parse
# as a stray name followed by a successful unqualified copy.
for i, old in enumerate(("action y with Price", "Price action y", "(Price) action y", "action:Price y")):
    stale = raw.replace("\n    action y =", ";\n    " + old + " =")
    reason = "name binding failed" if old.startswith("action:") else "source read failed"
    compare(f"Retired{i}", stale, failure=reason, at=old)
compare("StrayWitness", nominal.replace("\n    action y =", ";\n    Parsing action y ="),
        failure="source read failed", at="Parsing action y")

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
