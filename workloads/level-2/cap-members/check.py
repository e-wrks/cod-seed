"""Check the public projection and private requirements of an imported parser cap."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve()
booter = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
previous = here.parents[1] / "level-3/parser-authoring/pcl/Boundary.cod"
checks = 0


def check(source, answer="8 41", *, errors=()):
    global checks
    client = root / "Use.cod"
    client.write_text(source)
    out = root / str(checks)
    out.mkdir()
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(out)
        r = subprocess.run(args, cwd=root, text=True, capture_output=True)
        checks += 1
        if errors:
            assert r.returncode == 1 and not any(out.iterdir()) and not r.stdout, (checks, source, r)
            assert all(t in r.stderr for t in errors), (checks, source, errors, r)
        else:
            assert not r.returncode and not r.stderr, (checks, source, r)
            assert r.stdout.split() == (answer.split() if mode == "--run" else []), (checks, source, r)
            if mode == "--emit-c-provider":
                assert all((out / ("cod_providers." + suffix)).stat().st_size for suffix in ("c", "h"))


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    tool = root / "bin/cod-booter"
    tool.parent.mkdir()
    shutil.copy2(booter, tool)
    (tool.parent / "clang").symlink_to((build / "bin/clang").resolve())
    lib = root / "lib"
    lib.mkdir()
    for archive in (build / "lib").glob("*.a"):
        (lib / archive.name).symlink_to(archive)
    shutil.copytree(build / "lib/cod", lib / "cod")

    source = (here / "Client.cod").read_text()
    library = (here / "Library.cod").read_text()
    (root / "Library.cod").write_text(library)
    check(source)
    check(source.replace("Manifest::", "Parsing::"))
    check(source.replace("extends Parsing { using @draft", "{ using @draft, using Parsing::@reject"))
    check(source.replace("using @draft", "using @draft, using Parsing::@reject"))
    check(source.replace("Parsing, during", "Parsing as Reader, during").replace("extends Parsing", "extends Reader"))
    for selector in ("@reject", ".."):
        check(source.replace("Parsing, during", "Parsing { " + selector + " }, during")
              .replace("Manifest::@reject", "@reject"))
    (root / "Other.cod").write_text(library)
    (root / "Link.cod").write_text('using "./Library.cod" Parsing\nexport cap Bridge extends Parsing {}\n')
    alias = source.replace("cap Manifest extends Parsing", 'using "./Link.cod" Bridge\ncap Manifest extends Bridge')
    check(alias)
    (root / "Link.cod").write_text('using "./Library.cod" Parsing as Bridge; export Bridge;\n')
    check(alias)
    (root / "Link.cod").write_text('export import "./Library.cod" Parsing as Bridge\n')
    check(alias)
    check(source.replace('cap Manifest', 'using "./Other.cod" during as another\ncap Manifest')
          .replace("    during(", "    another("), errors=("unproved", "Library.cod::Parsing::@active"))
    hidden = 'export cap Hidden { here @reject() -> ⊥ }\nexport proc hidden() -> void { behave Hidden::@reject() }\n'
    (root / "Hidden.cod").write_text(hidden)
    for parents in ("Hidden, Parsing", "Parsing, Hidden"):
        joined = source.replace('cap Manifest extends Parsing', 'using "./Hidden.cod" { Hidden, hidden }\n'
                                + 'cap Manifest extends ' + parents)
        check(joined)
        check(joined.replace('        refuse()', '        hidden()'), errors=("Hidden.cod::Hidden::@reject",))
        check(source.replace('cap Manifest extends Parsing', 'using "./Other.cod" Parsing as Hidden\n'
                             + 'cap Manifest extends ' + parents), errors=("distinct visible cap members",))
    check(source.replace("cap Manifest extends Parsing",
                         "cap Sub extends Parsing {}\ncap Manifest extends Sub, Parsing"))
    shadow = source.replace("proc item", "val symbol @active:UInt64;\nproc item").replace(
        "    during(", "    effect @active <- 3:UInt64\n    during(")
    check(shadow)
    check(shadow.replace("    during(", "    behave @print(number())\n    during("),
          errors=("unproved", "Library.cod::Parsing::@active"))
    check(source.replace("Parsing, during", "Parsing {..}, during").replace("Manifest::@reject", "@active"),
          errors=("name binding failed",))
    private = ("private cap member", "Library.cod::Parsing::@active")
    check(source.replace("Parsing, during", "Parsing as Chosen, during").replace("extends Parsing", "extends Chosen")
          .replace("Manifest::@reject", "Chosen::@active"), errors=private + ("Chosen::@active",))
    check(source.replace("Parsing, during", "Parsing { @active }, during"), errors=private)
    check(source.replace("Manifest::@reject", "Manifest::@active"), errors=private + ("Manifest::@active",))
    check(source.replace("using @draft", "using @draft, using Parsing::@active"), errors=private)
    check(source.replace("    during(", "    behave @print(number())\n    during("),
          errors=("unproved", "Library.cod::Parsing::@active"))
    check(source.replace("    effect Manifest::@reject = () => { return 41:UInt64 }", ""),
          errors=("no installed here", "Library.cod::Parsing::@reject"))
    check(source.replace("Manifest extends Parsing", "Manifest extends Unknown"), errors=("cap dependency",))
    check(source.replace("Manifest extends Parsing", "Manifest extends Manifest"), errors=("cyclic",))
    check(source.replace("Manifest::@reject", "Parsing::@missing"), errors=("no visible member",))
    # Keep the earlier client's algorithm identical. Change just the two
    # symbol declarations and qualify their uses in this temporary module.
    head, body = previous.read_text().split("view symbol @active:")
    body = body.split("export here symbol @reject() -> ⊥;")[1]
    (lib / "cod/pcl/Boundary.cod").write_text(head + """export cap Parsing {
    view @active:Context[S, P] ∀[const owner S, owner P],
    export here @reject() -> ⊥,
}""" + body.replace("@active", "Parsing::@active").replace("@reject", "Parsing::@reject"))
    manifest = (here / "Manifest.cod").read_text()
    for cap in ("Parsing", "Manifest"):
        check(manifest.replace("Manifest::", cap + "::"), "3 0 0 77 41 0 3 1 0")
    check(manifest.replace("    during(", "    behave @print(offset())\n    during("),
          errors=("unproved", "Boundary.cod::Parsing::@active"))
    print(checks, "cap member checks passed")
