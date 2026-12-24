"""CoD v0.8.2, Establishing a callable result. Run from the build checkout."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

caller = Path(__file__).with_name("Missing.cod").read_text()
price = "proc price(flag:bool) -> UInt8 { 42 }"


def body(text):
    return caller.replace("{ 42 }", "{ " + text + " }")


def caught(text):
    return body(text).replace('MissingReturnError;', '{ MissingReturnError, IndexOutOfBoundsError };')


throw = "throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)"
handler = "catch (bad:const IndexOutOfBoundsError)"
payload = "case flag of { _ -> { break 42:UInt8 } }"
arms = "case flag of { true -> { 42:UInt8 }; false -> { 43:UInt8 } }"
protected = "try { 42:UInt8 } finally { {} }"


def in_case(text):
    return "case flag of { _ -> { " + text + " } }"


def two_handlers(code, first, matching):
    other = "catch (other:const NullPointerException) { return 43 }"
    chosen = handler + " { " + matching + " }"
    clauses = [chosen, other] if first else [other, chosen]
    return caught("try { " + code + " } " + " ".join(clauses)).replace(
        "IndexOutOfBoundsError };", "IndexOutOfBoundsError, NullPointerException };")


def controls(seed=False):
    yield "Explicit", body("return 42"), "42 42"
    yield "Cleanup", body("defer { return 42 }"), "42 42"
    yield "ConditionalCleanup", body("defer { if (flag) return 42 }"), "42 91"
    yield "Conditional", body("if (flag) return 42"), "42 91"
    yield "Finally", body("try { 3 } finally { if (flag) return 42 }"), "42 91"
    yield "Function", caller.replace("proc price", "func price"), "42 42"
    yield "Transfer", caller.replace(price, """proc fixed() -> UInt8 { return 42 }
proc price(flag:bool) -> UInt8 { effect return fixed() }"""), "42 42"
    yield "ConditionalBlock", body("if (flag) { return 42:UInt8 }"), "42 91"
    yield "TrueReturn", body("if (true) { return 42:UInt8 }"), "42 42"
    yield "FalseElse", body("if (false) { {} } else { return 42:UInt8 }"), "42 42"
    yield "FalseBreak", body(in_case("try { return 42 } finally { if (false) { break } }")), "42 42"
    yield "ConditionalCase", body("case flag of { true -> { return 42 }; false -> { {} } }"), "42 91"
    yield "ConditionalProtected", body("try { if (flag) { return 42 } } finally { {} }"), "42 91"
    yield "FinalReturn", body(in_case("try { break } finally { return 42 }")), "42 42"
    yield "FinalChoice", body(in_case("try { return 42 } finally { if (flag) { break } }")), "91 42"
    nested = in_case("break") + "; behave @print(71:UInt64); return 42"
    yield "TwoDestinations", body(in_case("try { " + nested +
        " } finally { behave @print(78:UInt64); if (flag) { break } }")), "71 78 91 71 78 42"
    yield "EarlyExit", body("if (flag) { return 42 }; " + protected), "42 91"
    yield "ReturnAfterBreak", body(in_case("break") + "; return 42"), "42 42"
    yield "ConditionalHandler", caught("try { if (flag) { " + throw + " } } " + handler + " { return 42 }"), "42 91"
    yield "ReachedHandler", caught("try { " + throw + " } " + handler + " { return 42 }"), "42 42"
    yield "FallingHandler", caught("try { if (flag) { " + throw + " }; return 42 } " + handler + " { {} }"), "91 42"
    for first in (True, False):
        through = "try { " + throw + " } finally { if (flag) { return 42 } }"
        yield "Matching"+str(first), two_handlers(throw, first, "return 42"), "42 42"
        yield "Through"+str(first), two_handlers(through, first, "42:UInt8"), "42 91"
    yield "Escaping", caught(throw).replace(
        "catch (e:const MissingReturnError)", "catch (e:const IndexOutOfBoundsError)"
    ).replace("print(91:", "print(73:"), "73 73"
    yield "FinallyEscapes", caught("try { 42:UInt8 } finally { " + throw + " }").replace(
        "catch (e:const MissingReturnError)", "catch (e:const IndexOutOfBoundsError)"
    ).replace("print(91:", "print(73:"), "73 73"
    yield "FunctionArms", body(arms).replace("proc price", "func price"), "42 43"
    yield "FunctionProtected", body(protected).replace("proc price", "func price"), "42 42"
    if not seed:
        yield "ScanToReturn", body("case flag of { _ -> { fallthrough }; _ -> { return 42 } }"), "42 42"
        yield "ScanCleanup", body("case flag of { _ -> { try { fallthrough } finally { return 42 } }; _ -> { break } }"), "42 42"
        yield "BreakToReturn", body(in_case("try { break 19:UInt8 } finally { return 42 }")), "42 42"
        yield "FunctionPayload", body(payload).replace("proc price", "func price"), "42 42"
    yield "Void", 'using symbol "std:io" @print;\nproc f() -> void { 42 }\nf(); behave @print(7);\n', "7"


def failures():
    yield "Bare", caller, 3
    for name, text in [
        ("NeverTaken", "if (false) { return 42:UInt8 }"),
        ("DeadElse", "if (true) { {} } else { return 42 }"),
        ("Payload", payload), ("Arms", arms), ("Protected", protected),
        ("Replaced", in_case("try { return 42 } finally { break }")),
        ("ReplacedGuard", in_case("try { return 42 } finally { if (true) { break } }")),
        ("ReplacedNested", in_case("try { try { return 42 } finally { {} } } finally { break }")),
        ("AfterBreak", in_case("break; return 42")),
        ("AfterNestedBreak", in_case("break; { return 42 }")),
        ("FinalBreak", in_case("try { return 42 } finally { break; return 42 }")),
        ("Scan", "case flag of { _ -> { fallthrough }; _ -> { break } }"),
        ("DeadScan", "case flag of { _ -> { break; fallthrough }; _ -> { return 42 } }"),
        ("Rescan", "case flag of { _ -> { try { return 42 } finally { fallthrough } }; _ -> { break } }"),
        ("LiteralCase", "case true of { true -> { {} }; false -> { return 42 } }"),
        ("CaseGuard", "case flag of { _ | false -> { return 42 }; _ -> { 17:UInt8 } }"),
        ("DeadInside", in_case("if (false) { return 42 }; break")),
        ("TryDead", "try { if (false) { return 42 } } finally { {} }"),
        ("NestedCase", in_case(in_case("break") + "; break")),
        ("NestedIf", "if (flag) { " + protected + " } else { " + arms + " }"),
    ]:
        yield name, body(text), 3
    for first in (True, False):
        yield "Target"+str(first), two_handlers(throw, first, "42:UInt8"), 3
        yield "Neither"+str(first), two_handlers("42:UInt8", first, "return 42"), 3
    yield "CaughtReplaced", caught(in_case("try { " + throw + " } " + handler +
        " { return 42 } finally { break }")), 3
    yield "IdleHandler", caught("try { 42:UInt8 } " + handler + " { return 42 }"), 3
    yield "Caught", caught("try { " + throw + " } " + handler + " { 42:UInt8 }"), 3
    yield "Empty", body(""), 3
    yield "Typed", body("42:UInt8"), 3
    yield "Grouped", body("((42))"), 3
    yield "Decimal", body("(42.0)"), 3
    yield "Text", body('"hello"'), 3
    yield "Arithmetic", body("41:UInt8 + 1"), 3
    yield "Binding", body("val amount <- 42:UInt8"), 3
    yield "Pair", "proc price() -> UInt8 {}\nproc tax() -> UInt64 { 1 }\n", 1
    yield "NoCaller", "proc price() -> UInt8 {}\n", 1
    yield "NoCatch", "proc price() -> UInt8 { 42 }\nprice();\n", 1
    yield "Imported", caller.replace(price, 'using "./Prices.cod" price;'), 1


def checked(driver, source, root, name, answer=None, line=None, diagnostic=None):
    out = root / name
    out.mkdir()
    for mode, dest in [("--check-declarations", None), ("--emit-c-provider", out),
                       ("--emit-bc", out / "client.bc"), ("", out / "client.o"), ("--run", None)]:
        args = [driver, *([mode] if mode else []), source, *([dest] if dest else [])]
        r = run(args, cwd=root, text=True, capture_output=True, timeout=20)
        if line:
            module = "Prices.cod" if name == "Imported" else source.name
            assert r.returncode == 1 and not any(out.iterdir()) and not r.stdout, (name, r)
            column = 8 if name == "Imported" else 1
            error = "error: this scope can finish without returning a required value"
            if diagnostic:
                column, error = diagnostic
            if name == "UncheckedArm":
                column = 78
                error = "error: operand checking failed (code 10)"
                assert "return expects UInt8, got bool" in r.stderr, (name, r)
            assert f"{module}:{line}:{column}: {error}" in r.stderr, (name, r)
            if name == "Pair" and mode in ("--check-declarations", "--emit-c-provider"):
                assert f"{module}:2:1: {error}" in r.stderr and r.stderr.count(error) == 2, (name, r)
        else:
            assert r.returncode == 0 and not r.stderr, (name, r)
            assert r.stdout.split() == (answer.split() if mode == "--run" else []), (name, r)
            if dest == out:
                assert all((dest / f"cod_providers.{suffix}").stat().st_size for suffix in ("c", "h"))
            elif dest:
                assert dest.stat().st_size
                executable = out / "client"
                run([".deps/llvm/bin/clang", "-O1", dest, "build/lib/libcod-runtime.a",
                     "-o", executable], check=True)
                linked = run([executable], capture_output=True, text=True, timeout=10)
                assert linked.returncode == 0 and not linked.stderr and linked.stdout.split() == answer.split(), (name, linked)
    print(name, "rejected" if answer is None else answer or "silent")


def trusted(driver, source, root, name, answer):
    bc = root / "client.bc"
    run([driver, "--translate", source, "--emit-bc", bc], check=True)
    run([".deps/llvm/bin/clang", "-O1", bc, "build/lib/libcod-runtime.a", "-o", root / "client"], check=True)
    r = run([root / "client"], text=True, capture_output=True, check=True, timeout=10)
    assert r.stdout.split() == answer.split() and not r.stderr, (name, r)
    print(name, answer or "silent")


def verify(driver):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / ".cod/packages").mkdir(parents=True)
        source = root / "__main__.cod"
        for name, text, answer in controls(driver.name == "cod-seed"):
            source.write_text(text)
            if driver.name == "cod-seed":
                if name == "Transfer":  # Explicit tail transfer belongs to the checked booter here.
                    continue
                trusted(driver, source, root, name, answer)
            else:
                checked(driver, source, root, name, answer=answer)
        if driver.name != "cod-seed":
            # A loop with no exit supplies no evidence of fallthrough.
            source.write_text('using symbol "std:io" @print;\nproc parked() -> UInt8 { while (true) {} }\nbehave @print(7);\n')
            checked(driver, source, root, "Loop", answer="7")
            source.write_text(body("if (true) { return 42:UInt8 } else { return false }"))
            checked(driver, source, root, "UncheckedArm", line=3)
            (root / "Prices.cod").write_text("export " + price + "\n")
            for name, text, line in failures():
                source.write_text(text)
                checked(driver, source, root, name, line=line)


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
