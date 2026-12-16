"""Materialize single-change clients, then let the private compiler choose."""
from pathlib import Path
import subprocess
import sys
import tempfile

from groups import groups

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()
base = (here / "Automatic.cod.in").read_text()
ok = "10 20 10"
wrong = "error: operand checking failed (code 2)"


def part(text, start, end):
    return text[text.index(start):text.index(end)]


def publication(folder):
    method = part(base, "const proc Accepted.", "region Grammar")
    shape = 'using symbol "std:io" @print\nexport data Accepted { bit:bool }\n' + method
    (folder / "Shapes.cod").write_text(shape)
    relay = """using "./Shapes.cod" Accepted
using symbol "std:io" @print
export proc expose(action source:[-> bool] on Accepted from (@print) in G)
    -> action[-> bool] on Accepted from (@print) in G where [const owner G] {
    return source
}
"""
    (folder / "Keep.cod").write_text(relay)
    (folder / "Forget.cod").write_text(relay.replace("-> action[-> bool] on Accepted", "-> action[-> bool]"))
    use = base.replace('data Accepted { bit:bool }', 'using "./Shapes.cod" Accepted\nusing "./Keep.cod" expose')
    use = use.replace(method, "").replace("action selected = choose(left, right);",
                                         "action came = expose(left);\n    action selected = choose(came, right);")
    yield "KeepProof", use, ok
    yield "Alias", use.replace("Accepted", "Reader").replace('Shapes.cod" Reader', 'Shapes.cod" Accepted as Reader'), ok
    yield "Mismatch", use.replace("expose(left)", "expose(deny)"), wrong
    lost = use.replace("Keep.cod", "Forget.cod")
    yield "Lost", lost, wrong
    yield "Invocation", lost.replace("action selected = choose(came, right);", "").replace("!selected()", "!came()"), ok


def storage():
    t = base.replace("region Grammar {}", """array Grow[UInt64]:UInt64;
region Grammar {}
data Store[owner G] { action source:[-> bool] on Accepted from (@print) in G }""")
    t = t.replace("proc compare()", "proc compare(width:UInt64)").replace("make region {}", "make region(width -> ptr_bits) {}")
    t = t.replace("compare();", "compare(32); compare(64);")
    t = t.replace("    action selected = choose(left, right);", """    const ref slot = make Store in g { source = left };
    action read = slot.source;
    action selected = choose(read, right);
    const ref another = make Store in g { source = right };
    action tmp = another.source;
    slot.source = tmp;
    const ref moved = make Grow(131072:UInt64, 19:UInt64) in g;
    action current = slot.source;
    action after = choose(current, right);
    assert after();""")
    yield "Move", t, "10 20 20 10 10 20 20 10"
    yield "WrongStore", t.replace("source = left", "source = deny"), wrong
    yield "WrongWrite", t.replace("slot.source = tmp", "slot.source = retry"), wrong
    yield "DirectWriteLimit", t.replace("slot.source = tmp", "slot.source = right"), wrong
    yield "Unqualified", t.replace("source:[-> bool] on Accepted", "source:[-> bool]"), wrong


def preparation():
    support = """array Values[UInt64]:UInt64;
proc take(n:UInt64, action leaf:[-> bool] on Accepted from (@print) in G)
    -> action[-> bool] on Accepted from (@print) in G where [const owner G] {
    behave @print(n);
    defer { behave @print(n + 50:UInt64) }
    const ref check = make Values(3:UInt64, 0:UInt64);
    assert check[n] == 0:UInt64;
    return leaf
}
"""
    use = """    val ready <- false;
    try {
        action selected = choose(take(1:UInt64,left), take(2:UInt64,right));
        (ready <- true):void;
        assert !selected()
    } catch (err:const IndexOutOfBoundsError) { behave @print(33:UInt64) };
    behave @print(if (ready) { 41:UInt64 } else { 0:UInt64 })
}
compare();
"""
    prefix = base[:base.index("proc compare()")]
    bindings = part(base, "    own region g:", "    action retry =")
    source = ('using "std:exceptions" IndexOutOfBoundsError\n' + prefix + support +
              'proc compare() -> void {\n' + bindings + use)
    yield "Take", source, "1 51 2 52 10 41"
    yield "Fail", source.replace("take(2:", "take(3:"), "1 51 3 53 33 0"
    yield "FirstFails", source.replace("take(1:", "take(3:"), "3 53 33 0"
    refused = source.replace("make region {}", "make region(24:UInt64 -> max_backing_size) {}")
    yield "Refused", refused.replace("IndexOutOfBoundsError", "RegionCapacityExceededError"), "1 51 2 52 33 0"
    yield "NoAuthority", base.replace("where [owner G]", "where [const owner G]"), "error: const owner cannot supply"
    escape = """proc escape(arg:const Accepted in O)
    -> action[-> bool] on Pair from (@print) in O where [const owner O] {
"""
    yield "Escape", prefix + escape + bindings + "    return choose(left,right)\n}\n", "error: operand checking failed (code 5)"
    yield "ReadOnly", prefix + """data Cell[owner G] { action read:[-> bool] on Accepted from (@print) in G }
proc change(item:const Cell in G, action leaf:[-> bool] on Accepted from (@print) in G)
    -> void where [const owner G] {
    item.read = leaf
}
""", "error: operand checking failed (code 7)"


def factories(folder):
    # Export the same factories together, then change just their names.
    library = base[:base.index("proc compare")].replace("data ", "export data ").replace("proc choose", "export proc choose")
    first = library.index("export proc choose")
    second = library.index("export proc choose", first + 1)
    parser, predicate = library[first:second], library[second:]
    client = """using "./Library.cod" { Predicate, Accepted, choose }
using symbol "std:io" @print
region Grammar {}
""" + base[base.index("proc compare"):]
    (folder / "Library.cod").write_text(library)
    (folder / "ReverseLibrary.cod").write_text(library[:first] + predicate + parser)
    yield "Together", client, wrong
    yield "TogetherReverse", client.replace("Library.cod", "ReverseLibrary.cod"), wrong
    (folder / "Stored.cod").write_text(library[:first] + parser.replace("proc choose", "proc parsing") +
                                      predicate.replace("proc choose", "proc testing"))
    separate = client.replace("Library.cod", "Stored.cod").replace("Accepted, choose", "Accepted, Pair, Retry, parsing, testing")
    yield "Direct", separate.replace("choose(left", "parsing(left").replace("choose(deny", "testing(deny"), ok

    def wrapper(src, target):
        return src[len("export "):src.index("    const ref pair")] + "    return " + target + "(a,b)\n}\n"
    yield "BridgeLimit", separate.replace("proc compare()", wrapper(parser, "parsing") +
                                         wrapper(predicate, "testing") + "proc compare()"), "error: operand checking failed (code 5)"

    # Name the published receiver of the inner parser and consume it in
    # the same ordinary local family that serves the unrelated predicate.
    sub = 'using "./Stored.cod" { Predicate, Accepted, Pair as Subrule, parsing }\n'
    nested = base.replace(part(base, "data Predicate", "region Grammar"), sub)
    nested = nested.replace("a:[-> bool] on Accepted", "a:[-> bool] on Subrule")
    for name, use in [
        ("CrossInline", "action selected = choose(parsing(left,right), right);"),
        ("CrossNamed", "action came = parsing(left,right);\n    action selected = choose(came, right);"),
        ("CrossTyped", "action came:[-> bool] from (@print) in g = parsing(left,right);\n    action selected = choose(came, right);"),
    ]:
        yield name, nested.replace("action selected = choose(left, right);", use), ok
    yield "WrongOutput", base.replace("on Pair from", "on Retry from"), wrong
    yield "Forged", base.replace("-> action[-> bool] from", "-> action[-> bool] on Accepted from"), wrong
    limit = "error: generic call instantiation is outside the supported compiler profile"
    yield "Broad", base.replace("on Predicate from", "from"), limit
    yield "NoSupply", base.replace("from (@print) in G where [owner G]", "in G where [owner G]"), limit
    mapper = 'using "monad" (<&>)\nfunc keep(answer:bool) -> bool { return answer }\n'
    yield "BoolMapLimit", mapper + base.replace("choose(left, right)", "left <&> keep"), limit


def contracts():
    typed = base.replace("action selected =", "action selected:[-> bool] on Pair from (@print) in g =")
    yield "Complete", typed, ok
    yield "Incorrect", typed.replace("on Pair from (@print) in g", "on Retry from (@print) in g"), wrong
    yield "ResultSelection", typed.replace("choose(left, right)", "choose(deny, allow)"), wrong
    yield "WrongResult", typed.replace("[-> bool] on Pair from (@print) in g", "[-> UInt64] on Pair from (@print) in g"), wrong
    yield "ReceiverOnly", base.replace("action selected =", "action selected on Pair ="), "error: source read failed (code 12)"
    yield "ProcAsFunc", base.replace("action left:[-> bool] from (@print) in g = zero;",
                                     "func val left:()->bool on Accepted from (@print) in g <- zero;"), wrong
    fault = 'using "std:exceptions" IndexOutOfBoundsError\narray Bytes[UInt64]:UInt8;\n' + base
    signature = "const proc Accepted.(())() -> bool from (@print) {"
    fault = fault.replace(signature, signature + """
    defer { behave @print(31:UInt64) }
    const ref bytes = make Bytes(1:UInt64, 19:UInt8);
    if (!self.bit) { assert bytes[1:UInt64] == 19:UInt8 };""")
    fault = fault.replace("    assert !selected()", """    try {
        selected():void;
        behave @print(999:UInt64)
    } catch (error:const IndexOutOfBoundsError) { behave @print(41:UInt64) };
    assert right()""")
    yield "Exceptional", fault, "10 20 31 41 20 31"


def trials(folder):
    yield "Automatic", base, ok
    first = part(base, "proc choose(", "proc choose(action a:[-> bool] on Predicate")
    other = part(base, "proc choose(action a:[-> bool] on Predicate", "proc compare")
    yield "Reverse", base.replace(first + other, other + first), ok
    yield "Tie", base.replace(first, first + first), "error:"
    yield "Annotate", base.replace("action selected =", "action selected:[-> bool] from (@print) in g ="), ok
    yield "WrongProof", base.replace("left:[-> bool]", "left:[-> bool] on Predicate"), wrong
    yield "Mixed", base.replace("choose(left, right)", "choose(deny, right)"), wrong
    yield "WrongOwner", base.replace("const ref zero = make Accepted in g", """own region h:Grammar <- make region {};
    const ref zero = make Accepted in h""").replace("in g = zero", "in h = zero"), "error: operand checking failed (code 6)"
    yield "WrongKind", base.replace("proc compare()", "func compare()"), "error: a function cannot invoke a procedure"
    yield "MissingEffect", base.replace("from (@print) in g = zero", "in g = zero"), "error: operand checking failed (code 186)"
    yield "InferredLimit", base.replace("left:[-> bool] from (@print) in g = zero", "left = zero"), wrong
    relay = base.replace("choose(left, right)", "choose(forward(left), right)")
    yield "Erased", relay, wrong
    precise = relay.replace("rule:[-> bool] from", "rule:[-> bool] on Accepted from").replace(
        "-> action[-> bool] from", "-> action[-> bool] on Accepted from")
    yield "Forward", precise, ok
    yield "GenericLimit", precise.replace("on Accepted from (@print) in G)\n    -> action[-> bool] on Accepted from (@print) in G where [const owner G]",
                                          "on P from (@print) in G)\n    -> action[-> bool] on P from (@print) in G where [P, const owner G]"), "error: name binding failed"
    infix = "infix left 600 (<|>)\n" + base.replace("proc choose(", "proc (<|>)(")
    yield "UnrelatedFamily", infix.replace("choose(left, right)", "left <|> right").replace("choose(deny, allow)", "deny <|> allow"), "error: this infix spelling requires"
    func = (here / "Function.cod.in").read_text()
    yield "Function", func, "41"
    yield "WrongFunc", func.replace("on Above", "on Below"), wrong
    yield from publication(folder)
    yield from storage()
    yield from preparation()
    yield from contracts()
    yield from factories(folder)
    yield from groups()


def force_move(src):
    obj = src.with_suffix(".o")
    binary = src.with_suffix("")
    subprocess.run([tool, src, obj], check=True)
    subprocess.run([".deps/llvm/bin/clang", obj, here.parents[1] / "fixity-expressions/observe_move.c",
                    "-Wl,--wrap=mremap", "build/lib/libcod-runtime.a", "-o", binary], check=True)
    result = subprocess.check_output([binary], text=True)
    assert result == "10\n20\nresult region moved\n20\n10\n" * 2, result


def run(folder):
    failed = []
    missing = set(sys.argv[2:])
    for name, source, expected in trials(folder):
        path = folder / (name + ".cod")
        path.write_text(source)
        if sys.argv[2:] and name not in sys.argv[2:]:
            continue
        missing.discard(name)
        for mode in ["--check-declarations", "--run"]:
            r = subprocess.run([tool, mode, path], capture_output=True, text=True)
            if expected.startswith("error:"):
                good = r.returncode in [1, 2] and expected in r.stderr + r.stdout
            else:
                good = r.returncode == 0 and r.stdout.split() == ([] if mode == "--check-declarations" else expected.split())
            if not good:
                print(name, mode, r.returncode, (r.stderr + r.stdout)[:380], flush=True)
                failed.append(name)
        if name == "Move" and name not in failed:
            force_move(path)
        if name not in failed:
            print(name, expected, flush=True)
    if missing:
        sys.exit("unknown cases " + str(sorted(missing)))
    if failed:
        sys.exit("unexpected outcomes in " + str(sorted(set(failed))))


if sys.argv[1] == "--sources":
    folder = Path(sys.argv[2])
    folder.mkdir()
    for name, source, expected in trials(folder):
        (folder / (name + ".cod")).write_text(source)
else:
    with tempfile.TemporaryDirectory() as output:
        run(Path(output))
