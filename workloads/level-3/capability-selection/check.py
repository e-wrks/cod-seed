"""Run from the seed root. Change one proof, interpretation or consumer at a time."""
from pathlib import Path
from subprocess import run, PIPE, STDOUT
from tempfile import TemporaryDirectory
import shutil
import sys

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
failures = []


def check(label, path, result, error=None):
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        cmd = [tool, mode, path]
        if mode == "--emit-c-provider":
            cmd.append(target)
        proc = run(cmd, stdout=PIPE, stderr=STDOUT, text=True)
        text = proc.stdout.strip()
        if error and (result is None or mode == "--run"):
            ok = proc.returncode > 0 and any(e in text for e in error.split("|"))
        else:
            ok = proc.returncode == 0 and (mode != "--run" or text.split() == str(result).split())
        if not ok:
            failures.append((label, mode))
            print("FAIL", label, mode, proc.returncode, text[:330])
            break
    else:
        print(label, error or result)


def seal_cases(w):
    for stem in ("Compare", "Seals", "Equality"):
        shutil.copy(know / "seals" / (stem + ".cod"), w)
    code = (w / "Main.cod")
    client = (here / "Seal.cod.in").read_text()
    route = w / "Route.cod"
    header = '''using "./Equality.cod" { CrossEq, cross_eq }
using "ordering" { Ordering {..}, CrossComparable, cross_cmp }
'''
    e, c, d = "CrossEq[A,B]", "CrossComparable[A,B]", "CrossComparable[B,A]"

    def method(req, expr, result="UInt64", kind="func"):
        return (f"export {kind} route(a:const A in L, b:const B in R) -> {result}\n"
                f"    where [A, B, {''.join(r + ', ' for r in req)}const owner L, const owner R] "
                f"{{ return {expr} }}\n")

    def probe(label, family, result, error=None, src=client, heads=header):
        code.write_text(src)
        route.write_text(heads + family)
        check(label, code, result, error)

    base = method([e], "1:UInt64")
    joint = method([e, c], "3:UInt64")
    bare = method([], "9:UInt64")
    for n, order in enumerate(([e, c], [c, e])):
        def pair(left, right):
            return right + left if n else left + right

        for f, ret, cond, expected in [("cross_cmp", "Ordering", " == LT", 41), ("cross_eq", "bool", "", 0)]:
            call = client.replace("return route(reader.scan, ledger.seal)",
                                  "return if (route(reader.scan, ledger.seal)" + cond + ") { 41:UInt64 } else { 0:UInt64 }")
            simple = method([e], "EQ" if cond else "true", ret)
            probe(f"{f}-{n}", pair(simple, method(order, f + "(a,b)", ret)), expected, src=call)
        probe(f"plain-{n}", pair(bare, base), 1 if n else None, None if n else "import signature|generic call instantiation")
        probe(f"absent-{n}", pair(bare, method([d], "5:UInt64")), 9 if n else None, None if n else "import signature|generic call instantiation")
        probe(f"repeat-{n}", pair(base, method([e, e], "3:UInt64")), None, "duplicate")
        probe(f"invalid-body-{n}", pair(base, method(order, "true")), None, "field operations")
        probe(f"divide-{n}", pair(base, method(order, "3:UInt64 / 0:UInt64")), 0, "division by zero")
        probe(f"proc-{n}", pair(base, method(order, "3:UInt64", kind="proc")), None, "procedure")
        probe(f"same-{n}", pair(joint, method([c,e], "1:UInt64", kind="proc")), None, "duplicate")
        probe(f"different-result-{n}", pair(base, method(order, "true", "bool")), None, "operand")
    # Same implemented head with two different sets of prerequisites.
    shutil.copy(here / "native/Routing.cod", w)
    for i, other in enumerate(([e,c], [c], [c,d])):
        blocks = []
        for j, requirements in enumerate(([e], other)):
            tests = ",".join(requirements)
            blocks.append(f"""export knowhow Routing[A,B] where [A,B,{tests}] {{
    export func route(a:const A in L, b:const B in R) -> UInt64
        where [const owner L, const owner R] {{ return {j+1}:UInt64 }}
}}
""")
        for order in (1, -1):
            code.write_text('import "./Routing.cod" Routing\n' + header + "".join(blocks[::order]))
            check(f"conditional-{i}-{order}", code, None, "generic type instantiation")
    probe("only-E", base + joint, 1, src=client.replace(client.splitlines()[0], ""))
    probe("alias", base + joint.replace("CrossEq", "SealsEq"), 3,
          heads=header+'using "./Equality.cod" CrossEq as SealsEq\n')
    names = header + 'using "./Equality.cod" CrossEq as Same\n'
    renamed = """export func route(one:const X in J, two:const Y in K) -> UInt64
    where [X, Y, Same[X,Y], const owner J, const owner K] { return 2:UInt64 }
"""
    probe("renamed-duplicate", base + renamed, None, "duplicate signature", heads=names)
    probe("renamed-joint", base + renamed.replace("Same[X,Y]", "Same[X,Y], CrossComparable[X,Y]"), 2, heads=names)
    shutil.copy(w / "Equality.cod", w / "Other.cod")
    probe("other-origin", base + joint.replace("CrossEq", "Other"), 1,
          heads=header+'using "./Other.cod" CrossEq as Other\n')
    probe("both-operations", base + method([e,c], "if (cross_eq(a,b)) { 2:UInt64 } else { if (cross_cmp(a,b) == LT) { 3:UInt64 } else { 4:UInt64 } }"),
          None, "no completed body|generic call instantiation")
    # The selected implementation contributes its own kind and incoming set.
    src = client.replace("func check", "proc check").replace("return route(reader.scan, ledger.seal)",
        "return if (route(reader.scan, ledger.seal)) { 41:UInt64 } else { 0:UInt64 }")
    (w / "Threshold.cod").write_text("export symbol @threshold:UInt64;\n")
    install = 'using symbol "./Threshold.cod" @threshold\n'
    seals = w / "Seals.cod"
    original = seals.read_text()
    seals.write_text(original.replace("export data ScannedSeal", install + "export data ScannedSeal")
                     .replace("export func cross_eq", "export proc cross_eq")
                     .replace("scan.serial == expected.serial", "scan.serial == @threshold"))
    def supplied(value):
        return install + src.replace("behave @print", f"effect @threshold <- {value}:UInt64;\nbehave @print")
    for i, order in enumerate(([e,c], [c,e])):
        family = method([e], "true", "bool", "proc") + method(order, "cross_eq(a,b)", "bool", "proc")
        probe("missing-supply" + str(i), family, None, "supply is unproved", src)
        probe("supplied" + str(i), family, 41, src=supplied(16))
        probe("different-supply" + str(i), family, 0, src=supplied(17))
        probe("func-to-proc" + str(i), family.replace("export proc", "export func"),
              None, "field operations", supplied(16))
    seals.write_text(original)
    shutil.copy(w / "Compare.cod", w / "Second.cod")
    probe("ambiguous-C", base + joint, None, "multiple selected knowhow", 'using "./Second.cod" CrossComparable as C2\n' + client)


def vendor_cases(w):
    for stem in ("Vendor", "Models", "Plant"):
        shutil.copy(know / "relations" / (stem + ".cod"), w)
    client = (know / "relations/Scans.cod").read_text().split("    if (!matches")[0]
    client += "    return matches(x, y)\n}\nbehave @print(test());\n"
    header = 'using "./Vendor.cod" { HasSerial, SameSeal, SealMatch }\n'
    for name, binders, left, right, result, error in [
        ("fallback", "T", "HasSerial[T]", "SameSeal[T]", None, "ambiguous"),
        ("joint", "T", "HasSerial[T]", "HasSerial[T], SameSeal[T]", 2, None),
        ("forced", "T", "SealMatch[T,T]", "SameSeal[T]", None, "duplicate"),
        ("forced-joint", "T", "SealMatch[T,T], SameSeal[T]", "SameSeal[T]", None, "duplicate"),
        ("coincidence", "A,B", "SealMatch[A,B]", "SameSeal[A]", None, "ambiguous"),
        ("extra", "A,B", "SealMatch[A,B]", "SealMatch[A,B], SameSeal[A]", 2, None)
    ]:
        def method(req, value):
            return f"""export proc matches(a:const {binders[0]} in L, b:const {binders[-1]} in R) -> UInt64
    where [{binders}, {req}, const owner L, const owner R] {{ return {value}:UInt64 }}
"""
        for plant in (False, True):
            code = w / "Choice.cod"
            code.write_text(('using "./Plant.cod" SameSeal\n' if plant else '') + client)
            for i in (0, 1):
                bodies = [method(left, 1), method(right, 2)]
                (w / "Inspect.cod").write_text(header + ''.join(bodies[i:] + bodies[:i]))
                check(name + ("-plant" if plant else "-derived") + str(i), code, result, error)
                if plant and name == "fallback":
                    code.write_text('using "./Plant.cod" SameSeal\n' + client.replace(", HasSerial", ""))
                    check("plant-only" + str(i), code, 2)
                    code.write_text('using "./Plant.cod" SameSeal\n' + client)



know = here.parents[1] / "level-2/knowhow"
with TemporaryDirectory() as tmp:
    top = Path(tmp)
    target = top / 'provider'
    target.mkdir()
    for test in (seal_cases, vendor_cases):
        folder = top / test.__name__
        folder.mkdir()
        test(folder)
    defaults = know.parent / "argument-defaults"
    for stem, output in [("CheckSelection", "41 41 41 41 41"), ("CheckMode", "22 21 22 11"),
                         ("Before", "5 7 1"), ("CheckOrder", "1234 1111 1234")]:
        check(stem, defaults / (stem + ".cod"), output)
    check("overlap-default", here / "native/InputDefault.cod", None, "duplicate signature")
    trial = top / "Applied.cod"
    for label, replacement in (("bare-choice", "on Choice"), ("call-only", "")):
        trial.write_text((here / "native/Factory.cod").read_text().replace("on Choice[L,R,A,X1,X2,F1,F2]", replacement))
        check(label, trial, None, "7:28:")
    # Independent shared-context reduction from the real choice implementation.
    prefix = (here.parent / "action-receivers/Grouping.cod").read_text().split("proc p()")[0]
    state = prefix.replace("view Input[owner", "export view Input[owner").replace("func input(", "export func input(")
    trial.write_text(state)
    check("local-context", trial, "")
    trial.write_text(state.replace("view symbol", "export view symbol"))
    check("public-context", trial, None, "compiler scratch invalid layout")
    for stem in ("Named", "Consumer"):
        check(stem, here / "native" / (stem + ".cod"), 41)
    for stem, error in [("Alternative", "3:23:"), ("ActionOnly", "3:23:"), ("Carrier", "2:29:"),
                        ("FixedBridge", "3:37:"), ("Bridge", "2:29:"), ("Packet", "2:54:"),
                        ("Conditional", "3:40:"), ("Factory", "12:30:")]:
        check(stem, here / "native" / (stem + ".cod"), None, error)
if failures:
    sys.exit(str(failures))
