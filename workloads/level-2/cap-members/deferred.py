"""Prepared action calls. Run once per checked booter."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CALL = "defer bill();"
FIELD = "defer grammar.plan.read();"
FAULT = """using "std:exceptions" IndexOutOfBoundsError
array Row[UInt64]:UInt64;
proc fault() -> UInt64 {
    behave @print(3)
    ref row = make Row(1:UInt64, 7:UInt64)
    return row[1:UInt64]
}
"""


def local_cases(source):
    yield "Immediate", source.replace(CALL, "bill();"), "41 9"
    yield "Local", source, "9 47"
    yield "Block", source.replace(CALL, "defer { bill() }"), "9 47"
    yield "Copy", source.replace(CALL, "action copy = bill; defer copy();"), "9 47"
    unary = source.replace("(())()", "(())(n:UInt64)").replace("self.amount", "self.amount + n")
    yield "Unary", unary.replace("bill()", "bill(1)"), "9 48"
    yield "Early", unary.replace("bill()", "bill(raw.amount)"), "9 88"
    mark = "proc mark(n:UInt64) -> UInt64 { behave @print(n); return n }\n"
    ordered = unary.replace("proc demo", mark + "proc demo")
    yield "Order", ordered.replace(CALL, "defer bill(mark(1)); defer bill(mark(2));"), "1 2 9 49 48"
    # The cap-only presentation supports one input here. The explicit
    # signature below exercises both argument slots in the same call.
    two = ordered.replace("(())(n:UInt64) -> UInt64", "(())(n:UInt64, m:UInt64) -> UInt64 from (@print)")
    two = two.replace("self.amount + n", "self.amount + n * 10 + m")
    two = two.replace("Output::action bill", "action bill:[UInt64, UInt64 -> UInt64] from (@print) in g")
    yield "Pair", two.replace(CALL, "defer bill(mark(1), mark(2));"), "1 2 9 59"
    repeated = "for (i in 0:UInt64 .. 3:UInt64) { defer bill(mark(i), mark(i + 1)) }"
    yield "RepeatedPair", two.replace(CALL, repeated), "0 1 1 2 2 3 9 70 59 48"
    second = "try {{ defer bill(mark(1), fault()); }} catch (err:const IndexOutOfBoundsError) { behave @print(8) };"
    yield "FailedSecond", FAULT + two.replace(CALL, second), "1 3 8 9"
    rebind = "raw.amount <- 47:UInt64; raw = make Leaf in g { amount <- 79:UInt64 };"
    yield "Rebind", source.replace("raw.amount <- 47:UInt64;", rebind), "9 47"
    placed = """using symbol "std:io" @print
cap Output { using @print }
region Grammar {}
Output::functor read() -> UInt64 { behave @print(41); return 41:UInt64 }
proc demo() -> void {
    own region g:Grammar <- make region {}
    action bill in g = read
    defer bill();
    behave @print(9)
}
demo();
"""
    yield "Placed", placed, "9 41"
    yield "Direct", placed.replace(CALL, "defer read();"), "9 41"
    projection = """using "monad" pure
using symbol "std:io" @print
region Grammar {}
proc demo() -> void {
    own region g:Grammar <- make region {}
    action bill = make pure[val UInt64](41) in g
    defer bill();
    behave @print(9)
}
demo();
"""
    yield "Projection", projection, "9"
    yield "ProjectionNow", projection.replace(CALL, "behave @print(bill());"), "41 9"
    yield "Loop", unary.replace(CALL, "for (i in 0:UInt64 .. 3:UInt64) { defer bill(i) }"), "9 49 48 47"
    fee = source.replace("cap Output { using @print }",
                         "val symbol @fee:UInt64; cap Output { using @print, using @fee }")
    fee = fee.replace("self.amount", "self.amount + @fee")
    yield "Fee", fee.replace(CALL, "effect @fee <- 5:UInt64; " + CALL), "9 52"
    failed = FAULT + unary.replace(CALL, """try {{
        defer bill(7);
        defer bill(fault());
        behave @print(88)
    }} catch (err:const IndexOutOfBoundsError) { behave @print(8) };""")
    yield "FailedArgument", failed, "3 48 8 9"
    draining = FAULT + source.replace("return self.amount", "return fault()")
    draining = draining.replace(CALL, "try {{ defer { behave @print(7) }; " + CALL)
    draining = draining.replace("9:UInt64)", "9:UInt64)\n    }} catch (err:const IndexOutOfBoundsError) { behave @print(8) }")
    yield "FailedEntry", draining.replace("IndexOutOfBoundsError", "UnhandledDeferError"), "9 47 3 7 8"
    handled = FAULT + source.replace("return self.amount", "return fault()")
    catch = "defer catch (err:const IndexOutOfBoundsError) { behave @print(8) }; "
    yield "Handled", handled.replace(CALL, catch + "defer { behave @print(7) }; " + CALL), "9 47 3 7 8"
    returned = source.replace("demo() -> void", "demo() -> UInt64").replace("behave @print(9:UInt64)", "return 9:UInt64")
    yield "Pending", returned.replace("demo();", "behave @print(demo());"), "47 9"
    shadow = "effect @fee <- 5:UInt64; defer bill(); {{ effect @fee <- 3:UInt64; defer bill(); }};"
    yield "Shadow", fee.replace(CALL, shadow), "44 9 52"
    yield "MissingFee", fee, ("unproved",)
    yield "WrongType", unary.replace("bill()", "bill(false)"), ("10:11:", "operand")
    yield "MissingPermission", source.replace("using @print", ""), ("Output::action bill", "std:io::@print")


def field_cases():
    source = (HERE / "Replace.cod").read_text().split("    grammar.plan.read = y")[0]
    source = source.replace("cap Manifest {}", "cap Manifest { using @print }")
    for expr in ("self.value", "self.count + 1"):
        source = source.replace("return " + expr, f"behave @print({expr}); return {expr}")
    source += """    defer grammar.plan.read();
    grammar.plan.read = y
    target.count <- 78:UInt64
    behave @print(9:UInt64)
}
demo();
"""
    yield "Field", source, "9 41"
    yield "FieldArity", source.replace(FIELD, "defer grammar.plan.read(1);"), ("25:11:", "code 9")
    yield "Saved", source.replace(FIELD, "defer saved();"), "9 41"
    yield "Late", source.replace(FIELD, "defer { grammar.plan.read() }"), "9 79"
    yield "LateSaved", source.replace(FIELD, "defer { saved() }"), "9 41"
    both = source.replace("    target.count", """    defer grammar.plan.read();
    grammar.plan.read = saved
    const ref large = make Padding(1048576, 1) in grammar
    target.count""")
    for width in (32, 64):
        yield f"Move{width}", both.replace("region g:Grammar", f"region({width} -> ptr_bits) g:Grammar"), "9 79 41"


def verify(driver):
    checks = links = 0
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / ".cod/packages").mkdir(parents=True)
        source = root / "__main__.cod"
        for name, text, expected in [*local_cases((HERE / "Deferred.cod").read_text()), *field_cases()]:
            source.write_text(text)
            dest = root / name
            dest.mkdir()
            obj = dest / "client.o"
            for mode, output in (("--check-declarations", None), ("--emit-c-provider", dest),
                                 ("--emit-bc", dest / "client.bc"), ("", obj), ("--run", None)):
                args = [driver, *([mode] if mode else []), source, *([output] if output else [])]
                result = run(args, cwd=tmp, capture_output=True, text=True, timeout=30)
                checks += 1
                if isinstance(expected, tuple):
                    assert result.returncode == 1 and not result.stdout and not any(dest.iterdir()), (name, result)
                    assert all(word in result.stderr for word in expected), (name, result)
                else:
                    assert result.returncode == 0 and not result.stderr, (name, result)
                    assert result.stdout.split() == (expected.split() if mode == "--run" else []), (name, result)
                    if output == dest:
                        assert all((dest / ("cod_providers." + s)).stat().st_size for s in ("c", "h"))
                    elif output:
                        assert output.stat().st_size
            if name.startswith("Move"):
                observer = ROOT / "workloads/level-3/fixity-expressions/observe_move.c"
                exe = dest / "client"
                run([ROOT / ".deps/llvm/bin/clang", "-DTRACE_MOVES", observer, obj, "-Wl,--wrap=mremap",
                     ROOT / "build/lib/libcod-runtime.a", "-o", exe], check=True)
                result = run([exe], cwd=tmp, capture_output=True, text=True, timeout=15, check=True)
                assert result.stdout.split() == expected.split() and result.stderr.splitlines() == ["large move"], result
                links += 1
            print(name, "rejected" if isinstance(expected, tuple) else expected)
    print(checks, "commands and", links, "movement links passed")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
