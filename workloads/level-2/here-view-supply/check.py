"""Check the supplied position, the canonical view and the actual library boundary."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
booter = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
grammar = here.parents[1] / "level-3/parser-authoring"
session = (here / "Session.cod").read_text()
nested = (here / "Nest.cod").read_text()
live = (here / "During.cod").read_text()
marker = "this scalar symbol supply is unproved at its use"
checks = 0


def test(source, result="", supplier=session, error=""):
    global checks
    (work / "Session.cod").write_text(supplier)
    client = work / "__main__.cod"
    client.write_text(source)
    dest = work / str(checks)
    dest.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        r = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, source, supplier, r)
        if error:
            assert r.returncode == 1 and error in r.stderr, case
            assert not r.stdout and not any(dest.iterdir()), case
        else:
            assert not r.returncode and not r.stderr, case
            assert r.stdout.split() == (result.split() if mode == "--run" else []), case
            if mode == "--emit-c-provider":
                assert all((dest / ("cod_providers." + ext)).stat().st_size for ext in ["c", "h"]), case


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    tool = work / "bin/cod-booter"
    tool.parent.mkdir()
    shutil.copy2(booter, tool)
    (tool.parent / "clang").symlink_to((build / "bin/clang").resolve())
    lib = work / "lib"
    lib.mkdir()
    for archive in (build / "lib").glob("*.a"):
        (lib / archive.name).symlink_to(archive)
    shutil.copytree(build / "lib/cod", lib / "cod")
    shutil.copy2(grammar / "pcl/Boundary.cod", lib / "cod/pcl")
    test(nested, "8 3 8")
    single = nested.replace("inner() }}", "behave @print(read()) }}")
    single = single[:single.index("proc inner")] + single[single.index("proc test"):]
    test(single, "8")
    test(single.replace("wrap(8:UInt64) {{ behave @print(read()) }}",
                        "wrap(() => {{ behave @print(read()) }}, 8:UInt64)"), "8")
    # The installation covers only the second body, including after mapping a trailing block.
    pair = session.replace("here body()", "here before() -> void, here body()").replace(
        "    view c :=", "    before()\n    view c :=")
    send = "wrap(8:UInt64) {{ behave @print(read()) }}"
    test(single.replace(send, "wrap(() => {{}}, () => {{ behave @print(read()) }}, 8:UInt64)"),
         "8", supplier=pair)
    test(single.replace(send, "wrap(() => {{ behave @print(read()) }}, () => {{}}, 8:UInt64)"),
         error=marker, supplier=pair)
    test(single.replace(send, "wrap(() => {{ behave @print(read()) }}, 8:UInt64) {{}}"),
         "8", supplier=pair)
    test(single.replace(send, "wrap(() => {{}}, 8:UInt64) {{ behave @print(read()) }}"),
         error=marker, supplier=pair)
    test(single, "8 8", session.replace("    body()", "    body()\n    body()"))
    test(single, error=marker, supplier=session.replace("    effect @slot = c\n    body()",
                                                        "    if (i != 0:UInt64) { effect @slot = c; body() };\n    body()"))
    test(single, error=marker, supplier=session.replace("    body()", "    return"))
    test(single.replace("wrap(8:UInt64)", "wrap(read())"), error=marker)
    test(single.replace("wrap(8:UInt64) {{ behave @print(read()) }}",
                        "wrap(8:UInt64) {{}}; behave @print(read())"), error=marker)
    test(live, "3 0 0 77 41 0 3 1 0")
    # One argument expression and one forwarded name reach the same borrowed formal.
    forwarded = live.replace("cut, token", "cut, token, lexeme, space").replace(
        '        token("[")', '        lexeme("[")\n        space()')
    test(forwarded, "3 0 0 77 41 0 3 1 0")
    test(live.replace('token("[")', 'token(1:UInt64)'), error=":19:15: error: operation requires immutable String")
    test(live.replace("    during(input", "    behave @print(offset())\n    during(input"), error=marker)
    test(live.replace("    effect @reject = () => { behave @print(77:UInt64); return }", ""),
         error="Boundary.cod::@reject")
    print(checks, "callback-supply commands matched")
