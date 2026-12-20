"""Use the same visit and movement observers for direct and infix action calls."""
from pathlib import Path
import subprocess


def observe(build, tool, client, text, answer, visits, moves=0):
    work = client.parent
    client.write_text(text)
    obj = work / "client.o"
    exe = work / "client"
    examples = Path(__file__).resolve().parent.parents[1] / "level-3"
    subprocess.run([tool, "--emit-c-provider", client, work], check=True)
    subprocess.run([tool, client, obj], check=True)
    subprocess.run([build / "bin/clang", "-O1", "-I", work, "-DTRACE_MOVES",
                    "-Wl,--wrap=mremap", "-Wl,--wrap=cod_lang_region_reserve",
                    examples / "fixity-expressions/observe_move.c",
                    examples / "action-invocation-and-dispatch/reserve.c",
                    examples / "bind-passability/visit.c", work / "cod_providers.c",
                    obj, build / "lib/libcod-runtime.a", "-o", exe], check=True)
    run = subprocess.run([exe], text=True, capture_output=True, check=True)
    assert run.stdout.split() == answer.split(), run
    events = run.stderr.splitlines()
    assert [e for e in events if not e.startswith("requests ")] == visits, run
    print(next(e for e in events if e.startswith("requests ")), "moves", moves)


def visits(*steps):
    return ["large move" if s == "move" else f"visit {s}" for s in steps]


def traced(text, boundary):
    return (text.replace("region Arena", 'proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
            .replace("    defer {", "    mark(10:UInt64):void; defer { mark(11:UInt64):void;")
            .replace("    val tag <-", "    mark(20:UInt64):void; val tag <-")
            .replace("{ return value *", "{ mark(30:UInt64):void; return value *")
            .replace("    action x:[-> Hit[g]]", "    mark(1:UInt64):void; action x:[-> Hit[g]]")
            .replace(boundary, boundary + ";\n    mark(2:UInt64):void;"))
