"""Exercise declaration, selection and execution from a regular build."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
tool = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
shared = here.parents[2] / "booter/shared"
move = here.parents[1] / "level-3/fixity-expressions/observe_move.c"
seed = build / "bin/cod-seed"
checks = links = 0


def exercise(text, answer="41 43", *, errors=(), trusted=True):
    global checks, links
    source = work / "__main__.cod"
    source.write_text(text)
    out = work / str(checks)
    out.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        command = [tool, mode, source]
        if mode == "--emit-c-provider":
            command.append(out)
        r = subprocess.run(command, cwd=work, text=True, capture_output=True)
        checks += 1
        if errors:
            assert r.returncode == 1 and not r.stdout and not any(out.iterdir()), (text, r)
            assert all(word in r.stderr for word in errors), (text, errors, r)
        else:
            assert r.returncode == 0, (text, r)
            assert r.stdout.split() == (answer.split() if mode == "--run" else []), (text, r)
    if trusted and not errors:
        subprocess.run([seed, "--translate", source, "--emit-llvm", "direct.ll"], cwd=work, check=True)
        subprocess.run([build / "bin/clang", "direct.ll", build / "lib/libcod-runtime.a", "-o", "direct"],
                       cwd=work, check=True)
        trace = subprocess.check_output([work / "direct"], cwd=work, text=True)
        assert trace.split() == answer.split(), (text, trace)
        links += 1


def observe(source, output, events):
    module = work / "__main__.cod"
    module.write_text(source)
    subprocess.run([tool, module, "main.o"], cwd=work, check=True)
    subprocess.run([build / "bin/clang", "-I" + str(shared), "-I" + str(shared / "include"),
                    "-Wl,--wrap=cod_lang_region_singleton", "-DTRACE_MOVES", "-Wl,--wrap=mremap",
                    "main.o", here / "observe.c", move, build / "lib/libcod-runtime.a", "-o", "observer"],
                   cwd=work, check=True)
    r = subprocess.run([work / "observer"], text=True, cwd=work, capture_output=True)
    assert (r.returncode, r.stdout.split(), r.stderr.splitlines()) == (0, output.split(), events), (source, r)


def controllers():
    subprocess.run([build / "bin/clang", "-I" + str(shared), "-I" + str(shared / "include"),
                    "-Wl,--wrap=malloc,--wrap=free", here / "reservation.c",
                    build / "lib/libcod-runtime.a", "-o", "cells"], cwd=work, check=True)
    subprocess.run([work / "cells"], cwd=work, check=True)
    (work / "__main__.cod").write_text(direct)
    subprocess.run([tool, work / "__main__.cod", "plain.o"], cwd=work, check=True)
    plain = subprocess.check_output(["nm", "-u", "plain.o"], cwd=work, text=True)
    assert "cod_lang_region_singleton" not in plain, plain
    combined = (here / "Counted.cod").read_text()
    exercise(combined, trusted=False)
    observe(combined, "41 43", ["new", "reuse"])
    reuse = (here / "Reuse.cod").read_text()
    exercise(reuse, "41", trusted=False)
    observe(reuse, "41", ["new", "reuse"])
    typed = reuse.replace("first =", "first:const isEmpty in g =")
    exercise(typed, "41", trusted=False)
    exercise(typed.replace("first:const", "first:"), errors=("writable place", ":6:5:"))
    wrong = typed.replace("first:const isEmpty in g", "first:const isEmpty in h")
    exercise(wrong.replace("    const ref first", "    own region h:Grammar <- make region {}\n    const ref first"),
             errors=("actual owner", ":7:5:"))
    exercise(typed.replace(declaration, declaration + "\n" + declaration.replace("isEmpty", "another"))
             .replace("first:const isEmpty", "first:const another"), errors=("required type", ":7:5:"))
    moved = reuse.replace("region Grammar", "array Padding[UInt64]:UInt8;\nregion Grammar").replace(
        "    const ref other", "    const ref large = make Padding(1048576, 1) in g;\n    const ref other")
    observe(moved, "41", ["new", "large move", "reuse"])
    via = moved.replace("    const ref large", "    const ref saved = first\n    const ref large")
    via = via.replace("    assert first is second", """    assert first is second
    assert saved is first
    assert saved(0:UInt64)
    assert !other(1:UInt64)""")
    for head in [declaration, 'using "./IsEmpty.cod" isEmpty;']:
        caller = via.replace(declaration, head)
        exercise(caller, "41", trusted=False)
        observe(caller, "41", ["new", "large move", "reuse"])
        inferred = caller.replace("saved(0:UInt64)", "saved(0)").replace("other(1:UInt64)", "other(1)")
        exercise(inferred, "41", trusted=False)
        exercise(caller.replace("saved(0:UInt64)", "saved(false)"), errors=("code 2)",))
    same = reuse.replace(declaration, 'using "./IsEmpty.cod" isEmpty;\nusing "./Api.cod" check;').replace(
        "second = make ℩ isEmpty", "second = make ℩ check")
    observe(same, "41", ["new", "reuse"])
    exercise(same.replace("first =", "first:const check in g ="), "41", trusted=False)
    more = reuse.replace(declaration, declaration + "\n" + declaration.replace("isEmpty", "another"))
    observe(more.replace("    const ref other", "    const ref third = make ℩ another in g;\n    const ref other"),
            "41", ["new", "new", "reuse"])
    split = reuse.replace("    const ref second", "    own region h:Grammar <- make region {};\n    const ref second")
    split = split.replace("second = make ℩ isEmpty in g", "second = make ℩ isEmpty in h").replace(
        "assert first is second", "assert !(first is second)")
    observe(split, "41", ["new", "new"])
    for f in ["Region", "Here"]:
        text = (here / (f + ".cod")).read_text()
        exercise(text, "0 1", trusted=False)
        observe(text, "0 1", ["new", "reuse", "new", "reuse", "reuse", "reuse"])
    override = (here / "Override.cod").read_text()
    exercise(override, "0 1", trusted=False)
    observe(override, "0 1", ["new", "reuse", "reuse", "new", "reuse"] * 2 + ["reuse", "reuse"])
    region = (here / "Region.cod").read_text()
    exercise(region.replace(" X", " there"), errors=("actual owner", ":11:5:"))
    exercise(region.replace("owner X", "const owner X"), errors=("const owner", ":4:"))
    exercise(region.replace("anchor:Marker", "anchor:const Marker"), errors=("writable-target input", ":3:"))
    for invalid in ["make ℩ isEmpty", "make ℩ isEmpty() in g", "make ℩ isEmpty in g {}"]:
        exercise(reuse.replace("make ℩ isEmpty in g", invalid, 1), errors=("expected make ℩", ":6:"))
    mapping = here.parent / "monad-action-mapping"
    (work / "ReadyMapper.cod").write_bytes((mapping / "ReadyMapper.cod").read_bytes())
    source = (mapping / "__main__.cod").read_text()
    both = source.replace("    action mapped", "    const ref a = make ℩ map_decision in desk;\n    action mapped")
    both = both.replace("    action agreed", "    const ref b = make ℩ map_decision in desk;\n    assert a is b;\n    action agreed")
    exercise(both, "1 10 41 10 0 " * 2, trusted=False)
    observe(both, "1 10 41 10 0 " * 2, ["new", "reuse", "reuse"] * 2)
    bad = source.replace("    action mapped = source <&> map_decision;",
                         "    func unit = map_decision;\n    action mapped = source <&> unit;")
    exercise(bad, errors=("generic call instantiation", ":30:"))


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    direct = (here / "Direct.cod").read_text()
    declaration = next(row for row in direct.splitlines() if row.startswith("functor "))
    (work / "IsEmpty.cod").write_bytes((here / "IsEmpty.cod").read_bytes())
    (work / "Api.cod").write_text('export import "./IsEmpty.cod" isEmpty as check;\n')
    exercise(direct)
    exercise(direct.replace("functor ", "functor # named type\n").replace("test(7)", "test(7:UInt64)"))
    for selection in ['using "./IsEmpty.cod" isEmpty', 'import "./IsEmpty.cod" isEmpty',
                      'using "./Api.cod" check', 'import "./Api.cod" check']:
        exercise(direct.replace(declaration, "SELECT").replace("isEmpty", "empty")
                 .replace("SELECT", selection + " as empty;"))
        exercise(selection + " as empty;\nfunc empty(n:bool) -> bool { return n }\n",
                 errors=(":2:6:", "name binding failed"))
    exercise(direct.replace("isEmpty", "functor"))
    exercise(direct.replace("functor ", "func "))
    exercise(direct.replace("test(7)", "test(true)"), errors=("code 2)", ":8:23:"))
    other = "func isEmpty(n:bool) -> bool { return n }"
    for first, last in [(declaration, declaration), (declaration, other), (other, declaration),
                        ("data isEmpty {}", declaration)]:
        exercise(f"{first}\n{last}\n", errors=(":2:", "code 5)"))
    exercise(declaration.replace("n == 0", "self == 0"), errors=(":1:44:", "name binding failed"))
    exercise("export Empty::" + declaration + "\nproc later( -> void {}\n",
             errors=("cap-qualified functor", ":1:", ":2:"))
    procedure = (here / "Copy.cod").read_text()
    exercise(procedure, "2 8 2 2", trusted=False)
    observe(procedure, "2 8 2 2", ["new", "reuse"])
    prefix = procedure.split("proc demo()")[0]
    direct_only = prefix + "behave @print(direct());\n"
    exercise(direct_only, "8", trusted=False)
    subprocess.run([tool, work / "__main__.cod", "direct.o"], cwd=work, check=True)
    symbols = subprocess.check_output(["nm", "-u", "direct.o"], cwd=work, text=True)
    assert "cod_lang_region_singleton" not in symbols
    exercise(prefix.replace("Manifest { using @adjust }", "Manifest {}"), errors=("::@adjust",))
    quiet = procedure.replace("return @adjust", "return 41:UInt64")
    exercise(quiet, "41 41 41 41", trusted=False)
    exercise(quiet.replace("    effect @adjust <- 2:UInt64", ""), errors=("unproved",))
    inherited = quiet.replace("    effect @adjust <- 8:UInt64", "")
    exercise(inherited, "41 41 41 41", trusted=False)
    exercise(inherited.split("proc demo()")[0] + "proc use() -> void { behave @print(direct()) }\nuse();\n", errors=("unproved",))
    empty = quiet.replace("using @adjust", "")
    exercise(empty, "41 41 41 41", trusted=False)
    exercise(empty.replace("Manifest::action", "Alias::action"), errors=("required type",))
    exercise(empty.replace("action retained", "Alias::action retained"), errors=("required type",))
    exercise(empty.replace("    effect @adjust <- 8:UInt64", "").replace("proc direct", "func direct"), errors=("a function cannot invoke a procedure",))
    unary = (here / "Procedure.cod").read_text()
    exercise(unary, trusted=False)
    conversion = unary.replace("    own region g:Grammar <- make region {}\n", "").replace(
        "action selected in g = zero", "func selected = zero")
    exercise(conversion, errors=("required type",))
    exercise(conversion.replace("Empty::", ""), trusted=False)
    exercise(prefix + "proc shadow() -> void { val readCopy <- 74:UInt64\n    behave @print(readCopy) }\nshadow();\n",
             "74", trusted=False)
    qualified = (here.parent / "type-qualified/PriceContract.cod").read_text()
    exercise(qualified.replace("minimum", "functor"), "100", trusted=False)
    shadow = direct.replace(declaration, declaration + "\nfunc other(n:UInt64) -> bool { return false }")
    exercise(shadow.replace("func test = isEmpty", "func test = isEmpty; func isEmpty = other;"),
             "0 43", trusted=False)
    exercise("""using symbol "std:io" @print;
func own(n:UInt64) -> UInt64 { return n }
func functor(n:UInt64) -> UInt64 { return own(n) }
behave @print(functor(41));
""", "41")
    for publication in ["", "export "]:
        for kind in ["func", "proc"]:
            source = publication + declaration.replace("functor", "own " + kind) + "\nproc later( -> void {}\n"
            exercise(source, errors=("replace own func", f":1:{len(publication)+1}:", ":2:"))
            r = subprocess.run([seed, "--parse", work / "__main__.cod"], cwd=work, text=True, capture_output=True)
            assert r.returncode and "replace own func" in r.stderr, r
    controllers()
    print(checks, "checked commands and", links, "trusted links matched")
