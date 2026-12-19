"""Locate the export boundary using the same grammar in a disposable library."""
from pathlib import Path
import subprocess
import sys

tool, folder = sys.argv[1:]
app = Path(folder)
here = Path(__file__).parent
provider = app.parents[2] / "lib/cod/pcl/Alternative.cod"
if provider.resolve() != provider.absolute() or not app.parents[2].name.startswith("grammar."):
    raise ValueError("expected the temporary library made by verify.sh")
original = provider.read_text()
reader = (here / "Reader.cod").read_text().replace(" <: Parsing", "")
assert original.count("export type Parsing;") == 1
try:
    for name, declaration, site, reason in (
        ("EmptyParser", "export cap Parsing;", "EmptyParser.cod:105:9", "code 2"),
        ("RejectParser", 'using symbol "./Boundary.cod" @reject\nexport cap Parsing { using @reject }',
         "Alternative.cod:36:50", "generic type instantiation"),
    ):
        provider.write_text(original.replace("export type Parsing;", declaration).replace(" <: Parsing", ""))
        src = app / (name + ".cod")
        src.write_text(reader)
        dest = app / name
        dest.mkdir()
        for mode in ("--check-declarations", "--emit-c-provider", "--run"):
            args = [tool, mode, src]
            if mode == "--emit-c-provider":
                args.append(dest)
            run = subprocess.run(args, text=True, capture_output=True, timeout=60)
            assert run.returncode > 0 and not run.stdout and not list(dest.iterdir()), run
            assert any(site in line and reason in line for line in run.stderr.splitlines()), run
        print(name, site, reason)
finally:
    provider.write_text(original)
