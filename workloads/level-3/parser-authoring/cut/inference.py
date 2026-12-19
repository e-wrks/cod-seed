"""Check the same cut storage and ordinary operator decisions through all three commands."""
from pathlib import Path
import subprocess
import sys

tool, folder = sys.argv[1:]
here = Path(__file__).parent
root = Path(folder) / "inference"
root.mkdir()
count = 0


def check(name, source, answer=None, *, error=None, site=None):
    global count
    program = root / (name + ".cod")
    program.write_text(source)
    out = root / name
    out.mkdir()
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        cmd = [tool, mode, program]
        if mode == "--emit-c-provider":
            cmd.append(out)
        run = subprocess.run(cmd, capture_output=True, text=True, timeout=45)
        if error:
            expected = 2 if mode == "--run" and error == "selected transfer form" else 1
            if run.returncode != expected or run.stdout or any(out.iterdir()) or not any(
                program.name + ":" + site + ": error:" in line and error in line
                for line in run.stderr.splitlines()
            ):
                raise ValueError((name, mode, error, run.stdout, run.stderr))
        else:
            if run.returncode or run.stdout.split() != (answer.split() if mode == "--run" else []):
                raise ValueError((name, mode, run.stdout, run.stderr))
            if mode == "--emit-c-provider":
                for suffix in ("c", "h"):
                    assert (out / ("cod_providers." + suffix)).stat().st_size
        count += 1


places = (here / "Places.cod").read_text()
normal = "42 73 73 75 7"
check("Places", places, normal)
check("Explicit", places.replace("var cuts ->", "val var cuts:UInt64 ->"), normal)
check("Adjacent", places.replace("run.cuts\n    cuts", "run.cuts cuts"), normal)
check("Comment", places.replace("var cuts ->", "var # slot\n        cuts ->"), normal)
check("Owner", places.replace("var saved ->", "var saved:UInt64 in p ->"), normal)
check("OtherOwner", places.replace("var saved ->",
    "own region q:Run <- make region { current = make Counter { cuts <- 50 } }\n    var saved:UInt64 in q ->"),
    error="actual owner disagrees", site="23:5")
check("Stored", places.replace("var saved ->", "var unused -> p.current\n    var saved ->"),
      error="code 190", site="22:5")
check("Temporary", places.replace("cuts -> @active.run.cuts", "cuts -> 41:UInt64"),
      error="code 190", site="10:5")
check("Byte", places.replace("var cuts ->", "var cuts:UInt8 ->"), error="code 2", site="10:5")
readonly = places.replace("var cuts ->", "var cuts:const UInt64 ->")
check("Read", readonly.replace("    cuts <-:+ 1\n", ""), "41 73 73 75 7")
check("Readonly", readonly, error="code 7", site="11:5")
check("ReadonlySource", """data Counter { cuts:UInt64 }
proc edit(c:const Counter in P) -> void ∀[const owner P] {
    var n -> c.cuts
    n <-:+ 1
}
""", error="code 7", site="4:5")
check("Grouped", places.replace(":+ 1", ":+ ((1))"), normal)
check("MinusZero", places.replace(":+ 1", ":+ -0"), "41 73 73 75 7")
check("Max", places.replace("cuts <- 41", "cuts <- 0").replace(":+ 1", ":+ 18446744073709551615"),
      "18446744073709551615 73 73 75 7")
check("Overflow", places.replace(":+ 1", ":+ 18446744073709551616"), error="source read failed", site="11:15")
check("Negative", places.replace(":+ 1", ":+ -1"), error="outside the selected scalar", site="11:15")
for typ in ("UInt8", "Int64"):
    check("Wrong" + typ, places.replace(":+ 1", ":+ 1:" + typ), error="code 2", site="11:5")
check("Arithmetic", places.replace(":+ 1", ":+ 1 cuts <-:* 2 cuts <-:- 4 cuts <-:/ 2 cuts <-:% 9"),
      "4 73 73 75 7")

defaults = """using symbol "std:io" @print;
func kind(n:UInt8) -> UInt64 { return 8 }
func kind(n:Int64) -> UInt64 { return 64 }
default UInt8, Int64;
proc test() -> void {
    val x <- 1
    val y <- 256
    val z <- 40:UInt64
    z <-:+ 2
    behave @print(kind(x))
    behave @print(kind(y))
    behave @print(z)
}
test();
"""
check("Default", defaults, "8 64 42")
check("Reverse", defaults.replace("UInt8, Int64", "Int64, UInt8"), "64 64 42")
check("Call", defaults.replace(":+ 2", ":+ kind(1)"), error="ambiguous", site="9:12")
check("Narrow", defaults.replace("40:UInt64", "40:UInt8"), error="code 2", site="9:5")
print(count, "alias, transfer and default checks")

# Changing the spelling to augmented transfer must not bypass selection.
# The operator is visible either locally or through the same exported name.
arithmetic = (here / "Arithmetic.cod").read_text()
method = arithmetic.splitlines()[1]
for origin in ("Local", "Imported"):
    for signature, first, second in (
        ("Chosen", "UInt64", "UInt64"),
        ("Tie", "UInt64", "UInt8"),
        ("Unrelated", "UInt8", "UInt8"),
    ):
        name = origin + signature
        definition = f"func (+)(l:{first}, r:{second}) -> UInt64 {{ return 97 }}"
        if origin == "Imported":
            (root / (name + ".cod")).write_text("export " + definition + "\n")
            definition = f'using "./{name}.cod" (+)'
        transfer = arithmetic.replace(method, definition)
        ordinary = transfer.replace("n <-:+ 1;", "n <- n + 1;")
        typed = transfer.replace(":+ 1;", ":+ 1:UInt64;")
        if signature == "Chosen":
            check(name + "Add", ordinary, "97")
            for suffix, src in (("Bare", transfer), ("Typed", typed)):
                check(name + suffix, src, site="5:5", error="selected transfer form")
            check(name + "Other", transfer.replace(":+", ":-"), "40")
        elif signature == "Tie":
            check(name + "Add", ordinary, site="5:10", error="ambiguous")
            check(name + "Bare", transfer, site="5:5", error="ambiguous")
            check(name + "Typed", typed, "42")
        else:
            check(name + "Add", ordinary, "42")
            check(name + "Bare", transfer, "42")
            check(name + "Typed", typed, "42")
# A sibling export of the same module cannot affect the alias update.
(root / "Family.cod").write_text("export " + method + "\nexport func unrelated() -> UInt64 { return 11 }\n")
check("Sibling", 'using "./Family.cod" unrelated\n' + places, normal)
for keyword in ("using", "import"):
    check("Place" + keyword, f'{keyword} "./Family.cod" (+)\n' + places,
          site="12:5", error="selected transfer form")
print(count, "commands including local and imported arithmetic")
