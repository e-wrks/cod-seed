"""Check published cap requirements and unused providers before applying an operator."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
tool = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
source = (build / "lib/cod/monad/Operations.cod").read_text()
select = (here / "Select.cod").read_text()
checks = 0


def check(program, error=""):
    global checks
    client.write_text(program + '\nusing symbol "std:io" @print;\nbehave @print(77:UInt64);\n')
    dest = work / str(checks)
    dest.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        result = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, program, result)
        if error:
            status = 2 if mode == "--run" and "knowhow signature" in error else 1
            assert result.returncode == status and error in result.stderr, case
            assert re.search(r"\.cod:\d+:\d+: error:", result.stderr), case
            assert not result.stdout and not any(dest.iterdir()), case
        else:
            assert not result.returncode and not result.stderr, case
            assert result.stdout.split() == (["77"] if mode == "--run" else []), case
            if mode == "--emit-c-provider":
                assert all((dest / ("cod_providers." + ext)).stat().st_size for ext in ["c", "h"]), case


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    client = work / "__main__.cod"
    check('using "monad/Operations.cod" { Monad, Alternative, (>>=), (<|>) }')
    check(source.replace("∃", "").replace("∀", "forall "))
    check(re.sub(r"\bM\b", "Family", re.sub(r"\bP\b", "Formal", source)))
    for before, after in [("A -> P", "A -> Q"), ("[P -> B]", "[Q -> B]"),
                          ("-> action[-> B]", "-> action[-> P]"),
                          ("with M ", "with A "), ("in G,", "in H,")]:
        check(source.replace(before, after), "name binding failed")

    check(select)
    check(select.replace("return x", "return y"))
    check(select.replace("export proc", "export func"))
    check(select.replace("X | Y", "Y | X | Y"))
    check(re.sub(r"\bA\b", "Item", select).replace("x:", "outer:").replace("return x", "return outer"))
    check(select.replace("Alternative[Policy]", "Alternative[UInt64]"), "name binding failed")
    other = select.replace("export cap Policy;", "export cap Policy; cap Other;")
    for before, after in [("X | Y", "X"), ("throwing Y", "throwing X"),
                          ("x:[-> A]", "x:[UInt64 -> A]"),
                          ("with Policy throwing X in", "with Other throwing X in"),
                          ("return x", "return 17:UInt64"), ("return x", "")]:
        check(other.replace(before, after), "does not satisfy the required knowhow signature")

print(checks, "cap operation commands passed")
