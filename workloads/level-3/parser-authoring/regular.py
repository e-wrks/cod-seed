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
    composed = (here / "Regular.cod").read_text()
    # Keep testing the direct caller against the unchanged public monad.
    grammar_start = composed.index("action note = ")
    grammar_end = composed.index("        plan = make Plan")
    reader = (composed[composed.index('using "pcl"'):grammar_start] +
              "action rule in g = readCopy\n" + composed[grammar_end:])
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

    # Exercise the actual grammar with selected operations separately.
    # The direct handoff and the two projections establish which methods
    # and receivers survive. Neither projection implements parser retry.
    kit = repo / "workloads/level-2/cap-operations"
    trial = work / "trial"
    (trial / "bin").mkdir(parents=True)
    shutil.copy2(driver, trial / "bin/cod-booter")
    driver = trial / "bin/cod-booter"
    (trial / "bin/clang").symlink_to((build / "bin/clang").resolve())
    shutil.copytree(build / "lib/cod", trial / "lib/cod")
    for archive in (build / "lib").glob("*.a"):
        (trial / "lib" / archive.name).symlink_to(archive)
    monad = trial / "lib/cod/monad/__modu__.cod"
    released = monad.read_text()
    monad.write_text('export import "./Operations.cod" { Monad, Alternative, (>>=), (<|>) }\n'
                     'infix left 700 (<$>)\ninfix left 500 (<&>)\n' +
                     released[released.index("export data (<$>)"):released.index("# Retain the two actions")])
    library = trial / "lib/cod/pcl/Parsing.cod"
    base = library.read_text() + '\nimport "monad" { Monad, Alternative }\n'
    binding = (kit / "Ordinary.cod").read_text().split("export cap Ordinary;", 1)[1].replace("Ordinary", "Parsing")
    choice = (kit / "Select.cod").read_text().split("export cap Policy;", 1)[1].replace("Policy", "Parsing")
    grammar = composed.replace('"pcl/Rules.cod"', '"pcl/Parsing.cod"')
    regular = library.read_text()
    library.write_text(base + binding + choice)
    replay(grammar, "note a 3:界\nnote b 1:\nnote c 0:\n",
           [1, 0, 12, 5, 6, 9, 12, 0, 22, 2, 9, *b"note byte", 0, 1, 23, 32, 28, 29, 32, 32])
    replay(grammar.replace("note <|> frame", "frame <|> note"), "frame a [3]:界\nframe b [1]:\nframe c [0]:\n",
           [1, 0, 15, 6, 7, 12, 15, 0, 28, 2, 12, *b"payload byte", 0, 1, 29, 41, 35, 36, 41, 41])
    library.write_text(base + binding + choice.replace("return x", "return y"))
    replay(grammar, "route a -> b\nroute z -> c\n", [3, 0, 12, 6, 7, 11, 12, 3, 13, 25, 19, 20, 24, 25])
    # Exercise the checked providers. Only the isolated monad root differs
    # from the build. Read the pin-independent rows as byte positions.
    library.write_text(regular)
    rows = []
    for row in (here / "frames.expected").read_text().splitlines():
        kind, *parts = row.split(" | ")
        if kind == "error":
            label = parts[1].encode()
            rows += [0, int(parts[0]), 2, len(label), *label, 0]
        else:
            rows += [{"frame": 1, "alias": 2, "route": 3}[kind], *map(int, parts)]
    replay(composed, (here / "frames.manifest").read_text(), rows)

    focus = app / "Crossing.cod"
    probe = (here / focus.name).read_text()
    rules = library.with_name("Rules.cod")
    accepted = rules.read_text()
    paths = [9, 1, 2, 3, 0, 9, 1, 2, 3, 41, 9, 1, 2, 3, 4, 1]

    def check_focus(source, expected=None, reason=None):
        focus.write_text(source)
        with tempfile.TemporaryDirectory(dir=work) as output:
            emitted = Path(output)
            for mode in ("--check-declarations", "--emit-c-provider", "--run"):
                command = [driver, mode, focus]
                if mode == "--emit-c-provider":
                    command.append(emitted)
                result = subprocess.run(command, text=True, capture_output=True)
                if reason:
                    assert result.returncode and reason in result.stderr, result
                    assert not result.stdout and not list(emitted.iterdir()), result
                else:
                    assert result.returncode == 0 and not result.stderr, result
                    assert result.stdout.split() == (list(map(str, expected)) if mode == "--run" else []), result
                    if mode == "--emit-c-provider":
                        for ext in ("h", "c"):
                            assert (emitted / f"cod_providers.{ext}").stat().st_size

    check_focus(probe, paths)
    # The operation owns both entries, even if the client never invokes it.
    idle = probe[:probe.index("proc enter(")] + "proc test() -> void { own region g:Grammar <- prepare(true, true) }\ntest();\n"
    check_focus(idle, [])
    rejected = "this method does not satisfy the required knowhow signature"
    for before, after in (
        ("second = right", "second = left"),
        ("self.second()", "self.first()"),
        ("other := self.second()", "other := self.second(); self.first():void"),
        ("self.next(a)", "self.next(self.first())"),
        ("delivered <- false", "delivered <- true"),
        ("pending.delivered <- true", "pending.outward <- true"),
        ("throwing X | Y", "throwing X"),
    ):
        assert before in accepted
        rules.write_text(accepted.replace(before, after, 1))
        check_focus(idle, reason=rejected)
    rules.write_text(accepted)
print("Rooted copy, configured leaves, both projections and five-way retry matched at both widths")
