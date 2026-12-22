"""CoD v0.7.1, Establishing a callable result. Run from the build checkout."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

caller = Path(__file__).with_name("Missing.cod").read_text()
price = "proc price(flag:bool) -> UInt8 { 42 }"


def body(text):
    return caller.replace("{ 42 }", "{ " + text + " }")


def controls():
    yield "Explicit", body("return 42"), "42 42"
    yield "Cleanup", body("defer { return 42 }"), "42 42"
    yield "ConditionalCleanup", body("defer { if (flag) return 42 }"), "42 91"
    yield "Conditional", body("if (flag) return 42"), "42 91"
    yield "Finally", body("try { 3 } finally { if (flag) return 42 }"), "42 91"
    yield "Function", caller.replace("proc price", "func price"), "42 42"
    yield "Transfer", caller.replace(price, """proc fixed() -> UInt8 { return 42 }
proc price(flag:bool) -> UInt8 { effect return fixed() }"""), "42 42"
    yield "Void", 'using symbol "std:io" @print;\nproc f() -> void { 42 }\nf(); behave @print(7);\n', "7"


def failures():
    yield "Bare", caller, 3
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


def checked(driver, source, root, name, answer=None, line=None):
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
    print(name, answer or "rejected")


def verify(driver):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / ".cod/packages").mkdir(parents=True)
        source = root / "__main__.cod"
        for name, text, answer in controls():
            source.write_text(text)
            if driver.name == "cod-seed":
                if name == "Transfer":  # Explicit tail transfer belongs to the checked booter here.
                    continue
                bc = root / "client.bc"
                run([driver, "--translate", source, "--emit-bc", bc], check=True)
                run([".deps/llvm/bin/clang", "-O1", bc, "build/lib/libcod-runtime.a", "-o", root / "client"], check=True)
                r = run([root / "client"], text=True, capture_output=True, check=True, timeout=10)
                assert r.stdout.split() == answer.split() and not r.stderr, (name, r)
                print(name, answer)
            else:
                checked(driver, source, root, name, answer=answer)
        if driver.name != "cod-seed":
            # A loop with no exit supplies no evidence of fallthrough.
            source.write_text('using symbol "std:io" @print;\nproc parked() -> UInt8 { while (true) {} }\nbehave @print(7);\n')
            checked(driver, source, root, "Loop", answer="7")
            (root / "Prices.cod").write_text("export " + price + "\n")
            for name, text, line in failures():
                source.write_text(text)
                checked(driver, source, root, name, line=line)


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
