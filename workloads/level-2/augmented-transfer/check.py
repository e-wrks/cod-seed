"""Compare a selected operation and the corresponding augmented transfer."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
level3 = here.parents[1] / "level-3"
review = level3 / "parser-authoring/cut"
build = Path(sys.argv[1]).resolve()
tool = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
seed = build / "bin/cod-seed"
clang = here.parents[2] / ".deps/llvm/bin/clang"
checks = 0
links = 0


def checked(name, text, expected="", *, error=None, incomplete=False, moves=0, fault=False):
    global checks
    source = work / (name + ".cod")
    source.write_text(text)
    output = work / name
    output.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        cmd = [tool, mode, source]
        if mode == "--emit-c-provider":
            cmd.append(output)
        result = subprocess.run(cmd, cwd=work, text=True, capture_output=True, timeout=45)
        checks += 1
        trace = result.stderr.splitlines()
        status = 8 if incomplete else 1 if error else 70 if mode == "--run" and fault else 0
        answer = expected.split() if mode == "--run" and not error else []
        if result.returncode != status or result.stdout.split() != answer:
            raise AssertionError((name, mode, status, answer, result))
        if error:
            if ("coverage incomplete" in result.stderr) != incomplete:
                raise AssertionError((name, mode, result.stderr))
            if any(output.iterdir()) or not all(word in result.stderr for word in error):
                raise AssertionError((name, mode, error, result.stderr))
            if name.startswith("Independent"):
                messages = [line for line in trace if ": error:" in line]
                assert len(messages) == 2 and ":5:" in messages[0] and "code 2)" in messages[0], trace
                assert ":9:" in messages[1] and "code 10)" in messages[1], trace
                assert not any("brand" in line or ":5:" in line and ": note:" in line for line in trace), trace
        elif mode == "--emit-c-provider":
            assert sorted(p.suffix for p in output.iterdir() if p.stat().st_size) == [".c", ".h"]
        elif mode == "--run":
            if trace.count("large move") != moves or fault != ("division by zero" in result.stderr):
                raise AssertionError((name, moves, fault, trace))


def trusted(text, answer):
    global links
    links += 1
    source = work / "__main__.cod"
    source.write_text(text)
    subprocess.run([seed, "--translate", source, "--emit-llvm", "source.ll"], cwd=work, check=True)
    subprocess.run([clang, "source.ll", build / "lib/libcod-runtime.a", "-o", "trusted"], cwd=work, check=True)
    out = subprocess.check_output([work / "trusted"], cwd=work, text=True)
    assert out.split() == answer.split(), (text, out)


def transfers():
    original = (here / "Select.cod").read_text()
    use = "select(row).n <-:+ replace(row)"
    update = "var n -> select(row).n; n <- n + replace(row)"
    # 10 and 20 count destination selection and right operand. The latter
    # grows the same owner and writes 70 before returning one.
    for form, operation in [("Ordinary", update), ("Augmented", use)]:
        source = original.replace(use, operation)
        checked(form, source, "10 20 42 " * 2, moves=2)
        for method, answer in [("97:UInt64", 97), ("l / (r - 1:UInt64)", None)]:
            definition = f"func (+)(l:UInt64, r:UInt64) -> UInt64 {{ return {method} }}"
            caller = source.replace("data Counter", definition + "\ndata Counter")
            if answer:
                checked(form+"Selected", caller, f"10 20 {answer} " * 2, moves=2)
            else:
                caller = caller.replace("    " + operation, "    defer { behave @print(row.n) };\n    " + operation)
                checked(form+"Failure", caller, "10 20 70", moves=1, fault=True)
    for grouped, expr, answer in [("Live", use, 83), ("Bits", "("+use+")", 42)]:
        caller = original.replace(use, "const ref result = " + expr)
        caller = caller.replace("behave @print(row.n)", "row.n <- 83:UInt64; behave @print(result)")
        checked(grouped, caller, f"10 20 {answer} " * 2, moves=2)
    readonly = original.replace(use, "const ref result = " + use + "; result <- 8")
    checked("ResultAccess", readonly, error=["code 7", ":19:"])


def operators():
    source = (review / "Arithmetic.cod").read_text()
    definition = source.splitlines()[1]
    for typed, literal in [("Bare", "1"), ("Typed", "1:UInt64")]:
        for name, expr in [("Normal", "n <- n + "), ("Update", "n <-:+ ")]:
            call = source.replace("n <-:+ 1", expr + literal)
            trusted(call, "97")
            for origin in ("Local", "Using", "Import"):
                for case, left, right in [("Same", "UInt64", "UInt64"), ("Tie", "UInt64", "UInt8"),
                                          ("Other", "UInt8", "UInt8")]:
                    stem = origin + case + name + typed
                    method = definition.replace("l:UInt64", "l:"+left).replace("r:UInt64", "r:"+right)
                    if origin != "Local":
                        (work / "Ops.cod").write_text("export " + method + "\n")
                        method = origin.lower() + ' "./Ops.cod" (+)'
                    text = call.replace(definition, method)
                    if case == "Tie" and typed == "Bare":
                        checked(stem, text, incomplete=True, error=["ambiguous", ":5:"])
                    else:
                        checked(stem, text, "97" if case == "Same" else "42")
    for label, use in [("Normal", "n <- n + "), ("Augmented", "n <-:+ ")]:
        exact = source.replace("r:UInt64", "r:UInt8").replace("n <-:+ 1", use+"1:UInt8")
        checked(label+"ExactByte", exact, "97")
        trusted(exact, "97")
        reference = source.replace("l:UInt64", "ref l:const UInt64 in A").replace(
            "UInt64 { return", "UInt64 ∀[const owner A] { return").replace("n <-:+ 1", use+"1")
        checked(label+"ReferenceLimit", reference, error=[":2:1:", "ordinary method family"])
    checked("OtherOp", source.replace(":+", ":-"), "40")
    checked("Alias", source.replace("n <-:+ 1", "var a -> n a <-:+ 1"), "97")
    checked("FullRight", source.replace(definition, "").replace("n <-:+ 1", "n <-:* 1:UInt64 + 2"), "123")
    for name, expr in [("Normal", "n <- n + "), ("Update", "n <-:+ ")]:
        later = source.replace(definition, "").replace("n <-:+ 1", expr + "1:Int64")
        later += "func other() -> UInt64 { return false }\n"
        checked("Independent" + name, later, incomplete=True, error=[":5:", ":9:"])


def budgets():
    global checks
    # Rejected bodies supply no value, even in a hosted command. Keep
    # earlier output files untouched. Check an imported failure as well.
    source = (review / "Arithmetic.cod").read_text()
    for label, term in [("Add", "n <- n + 0:Int64"), ("Transfer", "n <-:+ 0:Int64")]:
        child = work / (label + ".cod")
        bad = source.replace(source.splitlines()[1], "").replace("n <-:+ 1", term)
        child.write_text(bad + "func later() -> UInt64 { return false }\n")
        parent = work / ("Use" + label + ".cod")
        parent.write_text(f'using "./{child.name}" test;\ntest();\n')
        earlier = work / ("Prior" + label + ".cod")
        earlier.write_text("func earlier() -> UInt64 { return false }\n" + child.read_text())
        complete = work / "Terminal.cod"
        complete.write_text("func first() -> UInt64 { return false }\nfunc second() -> UInt64 { return (0:Int64) }\n")
        for file, lines in [(child, [5, 9]), (parent, [5, 9]), (earlier, [1, 6, 10]), (complete, [1, 2])]:
            for budget in (1, 2, 0):
                expected = lines[:budget or None]
                incomplete = file != complete or len(expected) < len(lines)
                options = ["--max-diagnostics", str(budget)] if budget else []
                for mode in ["--check-declarations", "--emit-c-provider", "--run", "object"]:
                    provider = work / "provider"
                    provider.mkdir(exist_ok=True)
                    artifact = work / "prior.o"
                    saved = [artifact, provider / "cod_providers.h", provider / "cod_providers.c"]
                    for path in saved:
                        path.write_bytes(b"previous output")
                    argv = [tool, *options]
                    if mode != "object":
                        argv.append(mode)
                    argv.append(file)
                    if mode == "object":
                        argv.append(artifact)
                    if mode == "--emit-c-provider":
                        argv.append(provider)
                    result = subprocess.run(argv, cwd=work, text=True, capture_output=True, timeout=30)
                    checks += 1
                    found = [int(line.split(".cod:")[1].split(":")[0])
                             for line in result.stderr.splitlines() if ": error:" in line]
                    assert found == expected, (argv, expected, result)
                    assert result.returncode == (8 if incomplete else 1), (argv, result)
                    assert ("coverage incomplete" in result.stderr) == incomplete, (argv, result)
                    assert not result.stdout and all(path.read_bytes() == b"previous output" for path in saved), result


def contexts():
    peers = (here / "Peers.cod").read_text()
    for origin, method in [("Intrinsic", ""), ("Unrelated", "func (+)(l:UInt8, r:UInt8) -> UInt64 { return 97 }")]:
        call = peers.replace("proc test", method + "\nproc test")
        checked(origin, call, "42 40 40 41 41 39 9 11 11")
        trusted(call, "42 40 40 41 41 39 9 11 11")
    source = (here / "Defaults.cod").read_text()
    for spelling, zero in [("Zero", "0"), ("MinusZero", "-0")]:
        call = source.replace("-0", zero)
        checked("Default" + spelling, call, "8 64 42")
        checked("Reverse" + spelling, call.replace("UInt8, Int64", "Int64, UInt8"), "64 64 42")
        checked("Tie" + spelling, call.replace(":+ 2", ":+ kind(" + zero + ")"), error=["ambiguous", ":9:"])
        for operation, expression in [("Ordinary", "z <- z + "), ("Augmented", "z <-:+ ")]:
            addition = call.replace("z <-:+ 2", expression + zero)
            checked(operation + spelling, addition, "8 64 40")
    for label, term in [("Sign", "-1"), ("Signed", "0:Int64"), ("Negation", "- 0"), ("Group", "-(0)")]:
        checked(label, source.replace(":+ 2", ":+ " + term), incomplete=label == "Signed", error=[":9:", "outside the selected scalar" if label == "Sign" else "code 2"])
    checked("Grouped", source.replace(":+ 2", ":+ ((2))"), "8 64 42")
    typed = """using symbol "std:io" @print;
func zero() -> UInt64 { return -0 }
behave @print(zero());
behave @print(-0:UInt64);
"""
    checked("Unsigned", typed, "0 0")
    trusted(typed, "0 0")
    checked("Declaration", """using symbol "std:io" @print;
enum Step:UInt8 { First = -0 }
func number(x:Step) -> UInt64 { return (x:UInt8):UInt64 }
behave @print(number(-0:Step));
""", "0")
    checked("SignBit", """using symbol "std:io" @print;
func sign(d:Float64) -> UInt64 {
    if (1.0:Float64 / d < 0.0:Float64) return 1;
    return 0
}
behave @print(sign(-0.0));
behave @print(sign(-0:Float64));
behave @print(sign((-0:Int64):Float64));
""", "1 1 0")


def places():
    text = (review / "Places.cod").read_text()
    for name, prefix in [("Bare", "var cuts"), ("Val", "val var cuts"), ("Typed", "var cuts:UInt64")]:
        checked(name, text.replace("var cuts", prefix), "42 73 73 75 7")
    checked("Comment", text.replace("var cuts", "var # counter\n         cuts"), "42 73 73 75 7")
    checked("Joined", text.replace("run.cuts\n    cuts", "run.cuts cuts"), "42 73 73 75 7")
    checked("Owner", text.replace("var saved", "var saved:UInt64 in p"), "42 73 73 75 7")
    checked("WrongOwner", text.replace("var saved",
        "own region q:Run <- make region { current = make Counter { cuts <- 50 } }\n    var saved:UInt64 in q"),
        error=[":23:5:", "actual owner disagrees"])
    checked("AllFive", text.replace(":+ 1", ":+ 1 cuts <-:* 2 cuts <-:- 4 cuts <-:/ 2 cuts <-:% 9"), "4 73 73 75 7")
    checked("Wider", text.replace(":+ 1", ":+ 1:UInt8"), "42 73 73 75 7")
    checked("Inexact", text.replace(":+ 1", ":+ 1:Int64"), incomplete=True, error=[":11:", "code 2"])
    checked("WrongType", text.replace("var cuts", "var cuts:UInt8"), error=[":10:", "code 2"])
    checked("ReadOnly", text.replace("var cuts", "var cuts:const UInt64"), incomplete=True, error=[":11:", "code 7"])
    checked("Temporary", text.replace("cuts -> @active.run.cuts", "cuts -> 41:UInt64"), error=[":10:", "code 190"])
    for mode in ("ref", "ptr"):
        checked(mode, text.replace("var cuts", mode + " var cuts"), error=[":10:"])
    checked("Max", text.replace("cuts <- 41", "cuts <- 0").replace(":+ 1", ":+ 18446744073709551615"),
            "18446744073709551615 73 73 75 7")
    (work / "Family.cod").write_text("export func (+)(l:UInt64,r:UInt64) -> UInt64 { return 97 }\n"
                                      "export func other() -> UInt64 { return 8 }\n")
    for mode in ("using", "import"):
        checked(mode, mode+' "./Family.cod" (+)\n' + text, "97 73 73 97 7")
    checked("Sibling", 'using "./Family.cod" other\n' + text, "42 73 73 75 7")


with tempfile.TemporaryDirectory() as scratch:
    work = Path(scratch)
    subprocess.run([clang, "-DTRACE_MOVES", "-c", level3 / "fixity-expressions/observe_move.c", "-o", work / "move.o"], check=True)
    link = work / "link"
    link.write_text(f'#!/bin/sh\nexec "{clang}" -Wl,--wrap=mremap "$@" "{work}/move.o"\n')
    link.chmod(0o755)
    os.environ["CC"] = str(link)
    transfers()
    operators()
    contexts()
    budgets()
    places()
    print(checks, "checked commands and", links, "seed links matched")
