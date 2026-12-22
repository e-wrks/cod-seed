"""Check the array slot used for diagnostic recovery and a moving row destination."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SOURCE = (HERE / "Recovery.cod").read_text()


def layouts():
    yield "sum", SOURCE
    for name, kind in [("record", "data"), ("native", 'data "C"')]:
        program = SOURCE.replace("data Site = Empty {} | Boundary", kind + " Site")
        program = program.replace("make Empty {}", "make Site { item <- 0; next <- 0 }").replace("make Boundary", "make Site")
        yield name, program[:program.index("    case rows")] + """    behave @print(rows[1].item)
    behave @print(rows[1].next)
    assert live == 17
}
test();
"""


def cases():
    for layout, program in layouts():
        yield layout + "-reserve", program, "3 17 41", True
        header = program[:program.index("    rows[1]")] + "}\ntest();\n"
        yield layout + "-size", header, "3", False
        yield layout + "-unlent", header.replace("const ref live = n", "val live <- n"), "3", False
        direct = program.replace("Sites(0,", "Sites(2,").replace("""    assert rows.size == 0
    reserve(rows, 3)
    behave @print(rows.size)
""", "")
        yield layout + "-direct", direct, "17 41", True
        sibling = "    const ref extra = make Growth(2, 3:UInt8)\n"
        yield layout + "-sibling", direct.replace("    rows[1]", sibling + "    rows[1]", 1), "17 41", True
        yield layout + "-small", direct.replace("1048576", "2").replace("1048575", "1"), "17 41", False


def check(driver, home):
    src = home / "__main__.cod"
    bc = home / "app.bc"
    exe = home / "app"
    clang = ROOT / ".deps/llvm/bin/clang"
    observer = ROOT / "workloads/level-3/fixity-expressions/observe_move.c"
    run([clang, "-DTRACE_MOVES", "-c", observer, "-o", home / "move.o"], check=True)
    for name, program, expected, moved in cases():
        src.write_text(program)
        run([driver, "--check-declarations", src], check=True)
        run([driver, "--emit-bc", src, bc], check=True)
        run([clang, "-O1", bc, ROOT / "build/lib/libcod-runtime.a", "-Wl,--wrap=mremap",
             home / "move.o", "-o", exe], check=True)
        result = run([exe], capture_output=True, text=True)
        assert result.returncode == 0 and " ".join(result.stdout.split()) == expected, (name, result)
        assert ("large move" in result.stderr.splitlines()) == moved, (name, result)
        print(name, expected, "large move" if moved else "no large move")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        check(Path(sys.argv[1]).resolve(), Path(tmp))
