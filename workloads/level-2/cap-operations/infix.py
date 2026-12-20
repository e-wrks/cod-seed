"""Check the proposed operator vocabulary without replacing the working monad module."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
examples = here.parents[1] / "level-3"
build = Path(sys.argv[1]).resolve()
driver = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
imports = 'export import "./Operations.cod" { Monad, Alternative, (>>=), (<|>) }\n'
ordinary = (here / "Ordinary.cod").read_text().split("\n", 1)[1]
policy = (here / "Select.cod").read_text().split("\n", 1)[1]
width = (examples / "bind-widening/WidthBind.cod").read_text()
pick = (examples / "bind-loan/PickBind.cod").read_text()
boolean = (examples / "declarative/Booleans.cod").read_text()
checks = 0


def check(source, trace="", error=""):
    global checks
    client.write_text(source)
    dest = work / str(checks)
    dest.mkdir()
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        result = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, result, source)
        if error:
            assert result.returncode in (1, 2) and error in result.stderr, case
            assert re.search(r"\.cod:\d+:\d+: error:", result.stderr), case
            assert not result.stdout and not list(dest.iterdir()), case
        else:
            assert result.returncode == 0 and not result.stderr, case
            assert result.stdout.split() == (trace.split() if mode == "--run" else []), case
            if mode == "--emit-c-provider":
                assert all((dest / ("cod_providers." + ext)).stat().st_size for ext in ("c", "h")), case


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    client = work / "__main__.cod"
    tool = work / "bin/cod-booter"
    tool.parent.mkdir()
    shutil.copy2(driver, tool)
    (work / "bin/clang").symlink_to((build / "bin/clang").resolve())
    shutil.copytree(build / "lib/cod", work / "lib/cod")
    for library in (build / "lib").glob("*.a"):
        (work / "lib" / library.name).symlink_to(library)
    monad = work / "lib/cod/monad"
    child = monad / "Operations.cod"
    operations = child.read_text()
    root = monad / "__modu__.cod"
    released = root.read_text()
    missing = "missing fixity declaration"
    incorrect = "expected one matching standard fixity declaration"
    mismatch = "operand does not match"

    check(boolean, "0 1 1")
    root.write_text(released.replace("infix left 600 (<|>)", ""))
    check(boolean, error=missing)
    root.write_text(released.replace("left 500 (>>=)", "right 500 (>>=)"))
    check(boolean, error=incorrect)

    root.write_text(imports + ordinary)
    check('using "monad" { Monad, Alternative, (>>=), (<|>) }\n')
    check(boolean, error="no selected knowhow implementation")
    check(width, "42 141 400")
    check(pick, "50 49 49 50 50 49")
    check(width.replace("Ordinary, Monad", "Ordinary as Run, Monad as Bind").replace("with Ordinary", "with Run"),
          "42 141 400")
    check(width.replace("(>>=)", "(>>=) as thenDo").replace("single >>= small", "thenDo(single, small)")
          .replace("single >>= large", "thenDo(single, large)").replace("full >>= large", "thenDo(full, large)"),
          "42 141 400")
    (work / "Again.cod").write_text('export import "monad" { Monad, Ordinary, (>>=) }\n')
    check(width.replace('"monad"', '"./Again.cod"'), "42 141 400")
    (work / "Again.cod").write_text('export import "monad" { Ordinary, Monad, (>>=) as apply }\n')
    check(width.replace('"monad"', '"./Again.cod"').replace("(>>=)", "apply as (>>=)"), "42 141 400")
    check(width.replace("single >>= large", "single >>= large >>= large"), "42 241 400")
    check(width.replace("single >>= large", "(single >>= large) >>= large"), "42 241 400")
    check(width.replace("single >>= large", "single >>= (large >>= large)"), error=mismatch)

    # These two bodies distinguish the chosen operand. They do not implement
    # parser retry. At rank 600 the choice groups before the bind at 500.
    pair = (here / "Pair.cod").read_text().replace("./Select.cod", "monad").replace(
        "(<|>)(first, second)", "first <|> second")
    combined = width.replace("Monad,", "Monad, Alternative, (<|>),")
    for second in (False, True):
        provider = policy.replace("return x", "return y") if second else policy
        root.write_text(imports + ordinary + provider)
        check(pair, "43 63" if second else "41 61")
        check(pair.replace("first <|> second", "(first <|> second)"), "43 63" if second else "41 61")
        root.write_text(imports + ordinary + provider.replace("export cap Policy;", "").replace("Policy", "Ordinary"))
        for choice in ("full <|> full", "(full <|> full)"):
            check(combined.replace("single >>= large", choice + " >>= large"), "42 400 400")
        check(combined.replace("single >>= large", "full <|> (full >>= large)"), "42 400 400" if second else "42 300 400")
        check(combined.replace("single >>= large", "full <|> single >>= large"), error=mismatch)
        check(combined.replace("single >>= large", "full <|> (single >>= large)"), "42 141 400" if second else "42 300 400")

    root.write_text(imports + ordinary)
    for rank, operator in ((500, ">>="), (600, "<|>")):
        declaration = f"infix left {rank} ({operator})"
        child.write_text(operations.replace(declaration, ""))
        check(width, error=missing)
        child.write_text(operations.replace(declaration, declaration.replace("left", "right")))
        check(width, error=incorrect)
        child.write_text(operations.replace(declaration, declaration.replace(str(rank), str(rank + 1))))
        check(width, error=incorrect)
        child.write_text(operations)
        root.write_text(declaration + "\n" + imports + ordinary)
        check(width, error=incorrect)
        root.write_text(imports + ordinary)

    # Changing a defining head and its clients consistently must not grant
    # an unrelated family the standard operator treatment.
    for head in ("Monad", "Alternative"):
        child.write_text(operations.replace(head, "Other"))
        root.write_text((imports + ordinary).replace(head, "Other"))
        check(width.replace(head, "Other"), error=incorrect)
    child.write_text(operations)
    (monad / "Other.cod").write_text(operations)
    check(width.replace("using symbol", 'using "monad/Other.cod" (>>=)\nusing symbol'), error="module selection failed")
    root.write_text(imports.replace("Operations.cod", "Other.cod") + ordinary)
    check(width, error=incorrect)

print(checks, "isolated infix commands passed")
