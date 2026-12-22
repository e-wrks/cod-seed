"""Exercise array count, range and visit contracts through one requested driver."""
from hashlib import sha256
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
DRIVER = Path(sys.argv[1]).resolve()
SEED = DRIVER.name == "cod-seed"
CLANG = ROOT / ".deps/llvm/bin/clang"
RUNTIME = ROOT / "build/lib/libcod-runtime.a"
OBSERVER = ROOT / "workloads/level-3/fixity-expressions/observe_move.c"


def fixture(name):
    return (HERE / (name + ".cod")).read_text()


def exercise(name, source, expected, *, move=False, image=False, options=(), quantities=None, diagnostic=None):
    with TemporaryDirectory() as directory:
        cwd = Path(directory)
        (cwd / ".cod/packages").mkdir(parents=True)
        (cwd / "Pages.cod").write_text(fixture("Pages"))
        if quantities is not None:
            (cwd / "Quantities.cod").write_text(quantities)
        (cwd / "__main__.cod").write_text(source)
        (cwd / "providers").mkdir()
        product = cwd / "client.bc"
        if SEED:
            commands = [["--translate", "__main__.cod", "--emit-bc", product]]
        else:
            commands = [["--check-declarations", "__main__.cod"],
                        ["--emit-c-provider", "__main__.cod", "providers"],
                        ["--emit-bc", "__main__.cod", product],
                        ["--run", "__main__.cod"]]
        for command in commands:
            result = run([DRIVER, *options, *command], cwd=cwd, capture_output=True, text=True)
            if expected is None:
                assert result.returncode > 0 and "error:" in result.stderr and "__main__.cod:" in result.stderr, (name, command, result)
                if diagnostic:
                    assert diagnostic in result.stderr, (name, command, result.stderr)
                assert not result.stdout and not product.exists() and not list((cwd / "providers").iterdir())
            else:
                assert result.returncode == 0, (name, command, result.stderr)
                if command[0] == "--emit-c-provider":
                    assert {p.name for p in (cwd / "providers").iterdir()} == {"cod_providers.c", "cod_providers.h"}
                if command[0] == "--run":
                    assert result.stdout.split() == expected.split(), (name, result)
                    if image:
                        (cwd / "rows.dbmr").unlink()
        if expected is not None:
            args = [CLANG, "-O1", product, RUNTIME, "-o", "app"]
            if move:
                args.extend(["-DTRACE_MOVES", OBSERVER, "-Wl,--wrap=mremap"])
            run(args, cwd=cwd, check=True)
            result = run(["./app"], cwd=cwd, check=True, text=True, capture_output=True)
            assert result.stdout.split() == expected.split(), (name, result)
            if move:
                assert "large move" in result.stderr.splitlines(), (name, result)
            if image:
                reject_changed_count(cwd, source)
        print(name, expected if expected is not None else "rejected")


def reject_changed_count(cwd, source):
    # Space beyond the last reachable array comes from an unused allocation.
    # The larger count fits the payload and the stored checksum is valid.
    path = cwd / "rows.dbmr"
    raw = bytearray(path.read_bytes())
    assert int.from_bytes(raw[24:32], "little") == 255
    assert int.from_bytes(raw[-24:-16], "little") >= 24 + 16 + 8 * 256
    raw[24:32] = (256).to_bytes(8, "little")
    digest = 14695981039346656037
    for byte in raw[:-8]:
        digest = ((digest ^ byte) * 1099511628211) % (1 << 64)
    raw[-8:] = digest.to_bytes(8, "little")
    path.write_bytes(raw)
    (cwd / "__main__.cod").write_text(source.replace("64:UInt64, true", "64:UInt64, false"))
    args = [DRIVER, "--translate", "__main__.cod", "--emit-bc", "read.bc"] if SEED else [
        DRIVER, "--emit-bc", "__main__.cod", "read.bc"]
    run(args, cwd=cwd, check=True)
    run([CLANG, "-O1", "read.bc", RUNTIME, "-o", "read"], cwd=cwd, check=True)
    result = run(["./read"], cwd=cwd, text=True, capture_output=True, check=True)
    assert result.stdout.split() == ["92"], result


custom = fixture("Custom")
trace = "10 20 30 0 40 20 30 1 40 20"
manual = custom.replace("for (item in list) { behave @print(item) }", """view c := list.iter()
    while (c.has_current()) {
        behave @print(c.current())
        c.advance()
    }""")
edited = manual.replace("const ref list = make Notes { count <- 2 }", "ref list = make Notes { count <- 1 }").replace(
    "view c := list.iter()", """view c := list.iter()
    list.count <- 2
    list = make Notes { count <- 0 }""")
exercise("Manual", manual, trace)
exercise("LiveReceiver", edited.replace("    list = make Notes { count <- 0 }", ""), trace)
moved = edited.replace("proc test() -> void {", """array Growth[UInt64]:UInt8
region Store {}
proc test() -> void {
    own region g:Store <- make region {}""").replace(
    "ref list = make Notes", "ref list:Notes in g = make Notes in g").replace(
    "list = make Notes { count <- 0 }", """list = make Notes in g { count <- 0 }
    ref more = make Growth(1048576, 7:UInt8) in g
    assert more[0] == 7:UInt8""")
exercise("SavedReceiver", moved, trace, move=True)
exercise("TagManual", fixture("TagManual"), "17 17")
exercise("Custom", custom, trace)
empty = custom.replace("count <- 2", "count <- 0")
exercise("EmptyCursor", empty.replace("@print(item) }", "@print(item) } else { behave @print(42) }"), "10 20 42")
exercise("Relay", custom.replace('"containers/interfaces" Iterable', '"./Quantities.cod" Walk as Guide').replace(
    "<: Iterable", "<: Guide"), trace, quantities='using "containers/interfaces" Iterable as Walk\nexport Walk;')
text = fixture("Runes").replace('Rune["A界A"]', '"a界"').replace('"A":Rune', '"界":Rune')
exercise("Text", 'using "string" String\n' + text, "1 1")
exercise("TextRelay", 'using "./Quantities.cod" String\n' + text, "1 1",
         quantities='using "string" String\nexport String;')
exercise("ZipString", 'using "string" String\n' + fixture("Zip").replace('Rune["AB"], Rune["CB"]', '"a界", "b界"'), "7")
exercise("Grouped", custom.replace("item in list", "item in (list)"), trace)
exercise("Walk", custom.replace('interfaces" Iterable', 'interfaces" Iterable as Walk').replace(
    "<: Iterable", "<: Walk"), trace)
body = "behave @print(item)"
functional = "\n".join(line for line in custom.splitlines() if not line.startswith("    behave @print("))
functional = functional.replace("proc", "func").replace(body, "assert item < 2") + "\nbehave @print(42);"
exercise("Functional", functional, "42")
need = custom.replace("data Notes {", "val symbol @fee:UInt64;\ndata Notes {").replace("@print(40)", "@print(@fee)")
exercise("Supply", need.replace("    for (item", "    effect @fee <- 40:UInt64\n    for (item"), trace)
for name, transfer, expected in [
    ("Break", "break", "10 20 30 0"), ("Return", "return", "10 20 30 0"), ("Continue", "continue", trace)
]:
    exercise(name, custom.replace(body, body + "; " + transfer), expected)
exercise("CalledCleanup", custom.replace(body, "deliver(item); continue").replace("proc test()", """
proc deliver(n:UInt64) -> void { defer { behave @print(51) }; behave @print(n) }
proc test()"""), "10 20 30 0 51 40 20 30 1 51 40 20")
exercise("Replaced", custom.replace("proc test()", """array Growth[UInt64]:UInt8
region Store {}
proc grow(list:Notes in G) -> void ∀[owner G] {
    ref more = make Growth(1048576, 7:UInt8) in G
    assert more[0] == 7:UInt8
}
proc test()""").replace("const ref list = make Notes { count <- 2 }", """own region g:Store <- make region {}
    ref list:Notes in g = make Notes in g { count <- 1 }
    const ref blank = make Notes in g { count <- 0 }""").replace(body, """
        if (item == 0) {
            list.count <- 2
            list = blank
            grow(list)
        }
        behave @print(item)
   """), trace, move=True)
iteration = "for (item in list) { " + body + " }"
failing = custom.replace("data Notes {", """using "std:exceptions" Exception
data Stop <: Exception { marker:UInt64 }
data Notes {""")
caught = "try { " + iteration + " } catch (e:const Stop) { behave @print(e.marker) }"
failure = "throw Stop { marker <- 91 }"
source = """proc choose(ref n:const Notes in O) -> ref const Notes in O ∀[const owner O] {
    behave @print(7)
    return n
}
"""
for label, code in [("Once", custom), ("OnceGrouped", custom.replace("in list", "in (list)")),
                    ("OnceManual", manual)]:
    call = code.replace("proc test()", source + "proc test()").replace(
        "in list", "in choose(list)").replace("in (list)", "in (choose(list))").replace("list.iter()", "choose(list).iter()")
    exercise(label, call, "7 " + trace)
abrupt = source.replace(" ∀", " throws Stop ∀").replace("return n", failure)
exercise("SourceFailure", failing.replace("proc test()", abrupt + "proc test()").replace(
    iteration, caught.replace("in list", "in choose(list)")), "7 91")
exercise("BodyFailure", failing.replace(iteration, caught).replace(body, failure), "10 20 30 91")
for name, method, normal, expected in [
    ("Acquire", "iter", "return { 0 -> pos, self -> notes }", "10 91"),
    ("Test", "has_current", "return self.pos < self.notes.count", "10 20 91"),
    ("Read", "current", "return self.pos\n", "10 20 30 91"),
    ("Advance", "advance", "self.pos <-:+ 1; return", "10 20 30 0 40 91"),
]:
    at = failing.index("." + method + "()")
    variant = failing[:at] + failing[at:].replace(" ∀[", " throws Stop ∀[", 1).replace(normal, failure + "\n", 1)
    exercise(name, variant.replace(iteration, caught), expected)
    if name in ("Read", "Advance"):
        exercise(name + "Empty", variant.replace(iteration, caught).replace("count <- 2", "count <- 0"), "10 20")
    exercise(name + "Manual", variant.replace(iteration, caught.replace(iteration,
        "view c := list.iter(); while (c.has_current()) { behave @print(c.current()); c.advance() }")), expected)
    if not SEED:
        exercise(name + "Unhandled", variant.replace("count <- 2", "count <- 0"), None)
if not SEED:
    exercise("NoStringView", 'using "containers/interfaces" Iterable\n' + text.split("func explicit_cursor")[0] +
             "behave @print(walk());", None)
    exercise("NoSupply", need.replace("count <- 2", "count <- 0"), None, diagnostic="scalar symbol supply")
    exercise("ProcedureAdvance", functional.replace("count <- 2", "count <- 0").replace(
        "func Cursor[O].advance", "proc Cursor[O].advance"), None, diagnostic="a function cannot invoke a procedure")
    free = custom.replace("(const Notes in O).iter()", "iter(n:const Notes in O)").replace("self -> notes", "n -> notes")
    exercise("FreeOnly", free, None)
    exercise("FreeExplicit", free.replace(iteration,
        "view c := iter(list); while (c.has_current()) { behave @print(c.current()); c.advance() }"), trace)
    exercise("Missing", custom.replace("data Notes <: Iterable[UInt64];", ""), None)
    exercise("BadItem", custom.replace("Iterable[UInt64]", "Iterable[UInt32]"), None)
    exercise("BadTest", custom.replace("has_current", "other"), None)
    exercise("Homonym", custom.replace('"containers/interfaces"', '"./Quantities.cod"'), None,
             quantities="export type Iterable[T];")
    exercise("BadEffects", custom.replace("count <- 2", "count <- 0").replace(
        "proc test()", "func test()").replace(body, "assert item == 0"), None)
    exercise("NoFeedback", custom.replace(body, "continue 3;"), None)

for name, expected in [("Counts", "1785 41 42"), ("Layout", "4294967311 42 43 255"),
                       ("Imported", "51"), ("Brand", "36"),
                       ("Visits", "17 41 2 8"), ("Recipients", "5"), ("Runes", "2 2"), ("Zip", "7")]:
    exercise(name, fixture(name), expected)
exercise("Moving", fixture("Moving"), "17 41 2 9 99", move=True)
exercise("NativeRow", fixture("NativeRow"), "7 41", move=not SEED)
exercise("Image", fixture("Image"), "255", image=True)
counts = fixture("Counts")
exercise("BoundsOff", counts[:counts.index("    try { behave")] + counts[counts.index("    try {\n"):],
         "1785 42", options=("--no-bounds-checks",))
for width in (32, 64):
    for name, source, expected in [
        ("Loans", fixture("Loans"), "19 41 41"),
        ("Nullable", fixture("Nullable"), "19 19 2"),
        ("Absent", fixture("Nullable").replace("(2, item)", "(2, null)"), "91 91 2")
    ]:
        exercise(name + str(width), source.replace("make region {}", "make region(%d -> ptr_bits) {}" % width),
                 expected, move=True)
names = fixture("Names")
if SEED:
    # The trusted translator cannot extract the nested lexical procedure.
    names = names.replace("{{", "{").replace("}}", "}").replace(
        "        const ref recipient = names[i]\n", "").replace("utf8_size(recipient)", "utf8_size(names[i])")
exercise("Names", names, "5")
for title, bounds in [("Typed", "0:UInt32 .. 2:UInt32"), ("Grouped", "(0 .. names.size)"),
                      ("GroupedPeers", "(0) .. (names.size)"), ("Saved", "limits")]:
    src = names.replace("0 .. names.size", bounds)
    if title == "Saved":
        src = src.replace("    for", "    val limits <- 0 .. names.size\n    for")
    exercise(title, src, "5")
literal = fixture("Recipients")
for title, source, count in [("Empty", "String[]", "0"), ("Repeated", '["Jo", "Jo", "Lin"]', "7")]:
    exercise(title, literal.replace('["Jo", "Lin"]', source), count)
exercise("Bound", literal.replace('for (recipient in ["Jo", "Lin"])',
    'const ref names = ["Jo", "Lin"]\n    for (recipient in names)'), "5")
static = """using symbol "std:io" @print
proc test() -> void {
    const ref a:const array[UInt64, UInt8] = [ITEMS]
    behave @print(a.size:UInt64)
}
test();
"""
exercise("StaticLimit", static.replace("ITEMS", ", ".join(["1:UInt64"] * 255)), "255")
if not SEED:
    vector = (HERE.parent / "vector-public-growth.cod").read_text()
    exercise("Vector", vector, "19 31 19 31")
    overflow = 'using "std:exceptions" InvalidCapacityError\n' + vector.replace(
        "width -> ptr_bits", "width -> ptr_bits, 1048576:UInt64 -> max_backing_size").replace(
        "visits.grow_filled(4:UInt64, fill);",
        """try { visits.grow_filled(4294967296:UInt64, fill) }
    catch (err:const InvalidCapacityError) { behave @print(42:UInt64) };
    visits.grow_filled(4:UInt64, fill);""")
    exercise("VectorLimit", overflow, "42 19 31 42 19 31")
    copy = fixture("Copy")
    exercise("Copy", copy, "5")
    exercise("GroupCopy", copy.replace("String(recipient)", "String((recipient))"), "5")
    exercise("NonText", """region Store {}
proc test() -> void {
    own region store:Store <- make region {}
    for (item in [true, false]) {{
        ref copy = make String(item) in store
    }}
}
test();
""", None)
    exercise("StaticOverflow", static.replace("ITEMS", ", ".join(["1:UInt64"] * 256)), None)
    exercise("ExplicitWrong", names.replace("0 ..", "0:UInt64 .."), None)
    exercise("BareBrand", fixture("Brand").replace("0:SheetRow", "0"), None)
    exercise("WriteCount", fixture("Counts").replace("val total", "full.size <- 3:UInt8; val total"), None)
    exercise("WriteItem", literal.replace("n <-:+", 'recipient = "Bob"; n <-:+'), None)
    exercise("WriteLoan", fixture("Loans").replace("behave @print(e.n)", "(e.n <- 71):void"), None)
    exercise("Feedback", fixture("Visits").replace("continue;", "continue 3;"), None)
    begin = fixture("TagManual").replace("(const Notes in O).iter()", "begin(list:const Notes in O)").replace(
        "self.tags", "list.tags").replace("list.iter()", "begin(list)")
    exercise("Begin", begin, "17 17")

packing = HERE.parent / "packing-slip"
quantities = (packing / "Quantities.cod").read_text().replace("forall[", "∀[")
if not SEED:
    exercise("PackingZip", (packing / "CheckZip.cod").read_text().replace("forall[", "∀["),
             "41 41", quantities=quantities)
observed = quantities.replace('default {}', 'default {}\nusing symbol "std:io" @print;').replace(
    'export func QuantityCursor[O].advance', 'export proc QuantityCursor[O].advance').replace(
    '    self.index <-:+', '    behave @print(40:UInt64);\n    self.index <-:+')
program = """using symbol "std:io" @print
proc test() -> void {
    const ref counts = make Quantities(2:UInt64, 17:UInt64)
    for (count in counts) { behave @print(count) }
}
test();
"""
direct = 'using "./Quantities.cod" Quantities\n' + program
explicit = direct.replace("for (count in counts) { behave @print(count) }", """view cursor := counts.iter()
    while (cursor.has_current()) {
        behave @print(cursor.current())
        cursor.advance()
    }""")
exercise("Explicit", explicit, "17 40 17 40", quantities=observed)
exercise("Authored", direct, "17 40 17 40", quantities=observed)
exercise("Local", observed.replace("export ", "") + program[program.index("proc test"):], "17 40 17 40")
if not SEED:
    competing = direct.replace("proc test()", """func (const Quantities in O).iter() -> UInt64 ∀[const owner O] {
    return 2:UInt64
}
proc test()""")
    exercise("Competing", competing, None, quantities=observed, diagnostic="ambiguous ordinary method selection")
    declaration = "array Quantities[UInt64]:UInt64\n"
    other = """array Other[UInt64]:UInt64
func (const Other in O).iter() -> UInt64 ∀[const owner O] { return 2:UInt64 }
"""
    unary = """func (const Quantities in O).iter(n:UInt64) -> UInt64 ∀[const owner O] { return n }
"""
    exercise("OtherReceiver", declaration + other + program, "17 17")
    exercise("Unary", declaration + unary + program, "17 17")
    if len(sys.argv) == 3:
        inputs = Path(sys.argv[2])
        output = "2 2 2 1 1 1"
        for name, digest in [
            ("Control", "6bf0d1cb61d7d8387fdfca4842795cfe3a1be0a03722040337120be3083395eb"),
            ("Rebind", "ff3d75fb11d655ffb2d69e8b94c61afc8275de9ca42e1804c905930a8ee0d5f5"),
            ("Merged", "c439cdf3fccb09832d74b54f9afb2189747c4befae8cf0110da24480d476eca0")]:
            raw = (inputs / (name + ".cod")).read_bytes()
            assert sha256(raw).hexdigest() == digest
            exercise(name, raw.decode(), output)
        exercise("Indexed", (inputs / "Control.cod").read_text().replace(":const array[String, UInt64]", ""), output)
        paper = (inputs / "Merged.cod").read_text().replace(
            "make String(recipient:String)", "make String(recipient)")
        assert sha256(paper.encode()).hexdigest() == "49fdcc04ca4de3ab327f834ac25a7d9eeb023f8fcc5be354f0fe032653b4b845"
        exercise("Unannotated", paper, output)
        exercise("DuplicateNames", paper.replace('"Lin"', '"Jo"'), output)
        empty = paper.replace('["Jo", "Lin"]', 'String[]').replace(
            "assert tx.size == 2\n    assert log", "assert tx.size == 0\n    assert log").replace(
            "assert sent == 2", "assert sent == 0")
        exercise("EmptyNames", empty[:empty.index("replay(Factory:Registration, true)")], "0 0 0")
