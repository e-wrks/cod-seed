"""Run the regular compiler on the rooted entry and both configured leaves."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
repo = here.parents[2]
build = Path(sys.argv[1]).resolve()
driver = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"


def replay(source, manifest, expected):
    client = app / "Regular.cod"
    client.write_text(source)
    (work / "changes.manifest").write_text(manifest)
    subprocess.run([driver, "--check-declarations", client], check=True)
    providers = app / "providers"
    providers.mkdir()
    subprocess.run([driver, "--emit-c-provider", client, providers], check=True)
    for ext in ("h", "c"):
        assert (providers / f"cod_providers.{ext}").stat().st_size
    shutil.rmtree(providers)
    obj = work / "reader.o"
    exe = work / "reader"
    subprocess.run([driver, client, obj], check=True)
    native = repo / "booter/native"
    subprocess.run([build / "bin/clang", "-O1", "-Wl,--gc-sections", "-ffunction-sections",
                    "-fdata-sections", "-I", repo / "booter/shared", "-I", repo / "booter/shared/include",
                    "-I", build / "first", obj, build / "first/cod_providers.c",
                    *(native / f"{name}_provider.c" for name in ("path", "source", "source_use")),
                    build / "lib/libcod-runtime.a", "-o", exe], check=True)
    result = subprocess.run([exe], cwd=work, text=True, capture_output=True, check=True)
    assert not result.stderr and result.stdout.split() == list(map(str, expected * 2)), result


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    app = work / "workloads/level-3/parser-authoring"
    app.mkdir(parents=True)
    (work / "booter").symlink_to(repo / "booter")
    shutil.copy2(here / "Tree.cod", app)
    reader = (here / "Regular.cod").read_text()
    replay(reader, "copy a from b\nunknown\ncopy c from d\n",
           [2, 0, 13, 5, 6, 12, 13, 0, 14, 1, 4, *b"copy", 0, 2, 22, 35, 27, 28, 34, 35])
    # Invoke the two real unary leaves independently of operator selection.
    bodies = reader.replace("proc read(plan:", "region Local {}\nproc read(plan:")
    for selected, label in (("message", b"note byte"), ("payload", b"payload byte")):
        local = bodies.replace("    val empty <- plan.read()", f"""    own region h:Local <- make region {{}}
    Manifest::action message = make Body(true) in h
    Manifest::action payload = make Body(false) in h
    identifier(@draft.name, "name")
    val empty <- {selected}(1) == 0""")
        replay(local, "a:a\nb:\nc:c\n",
               [1, 0, 3, 0, 1, 2, 3, 0, 6, 2, len(label), *label, 0, 1, 7, 10, 7, 8, 9, 10])
print("Rooted copy and both one-byte receivers recovered at both widths")
