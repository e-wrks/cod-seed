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


def check(source, answer="8 41", *, errors=(), hosted_status=1):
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
            assert r.returncode == (hosted_status if mode == "--run" else 1) and not any(out.iterdir()) and not r.stdout, (checks, source, r)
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
                             + 'cap Manifest extends ' + parents), errors=("distinct visible cap members", "Manifest::@reject",
                                    "Library.cod::Parsing::@reject", "Other.cod::Parsing::@reject"))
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
    # A repeated direct name is invalid before client use. Inherited
    # names may coexist until a selector needs a unique visible origin.
    for a, b in (("val @a:UInt64", "val @a:UInt64"),
                 ("export here @a() -> ⊥", "here @a() -> ⊥"),
                 ("val @a:UInt64", "export here @a() -> ⊥")):
        for left, right in ((a, b), (b, a)) if a != b else ((a, b),):
            check(f"cap Test {{\n    {left},\n    {right},\n}}\n",
                  errors=("duplicate declaration", "Use.cod:2:", "Use.cod:3:", "Test::@a"))
    (root / "Bad.cod").write_text("export cap Broken {\n    export val @fee:UInt64,\n    val @fee:UInt64,\n}\n")
    check('using "./Bad.cod" Broken\n', errors=("duplicate declaration", "Bad.cod:2:", "Bad.cod:3:"))
    inherited = """cap Parent { export val @fee:UInt64 }
cap Other { export val @fee:UInt64 }
cap Child extends Parent, Other {}
"""
    pay = """proc pay() -> void { effect Child::@fee <- 7:UInt64 }
pay();
"""
    check(inherited, "")
    for parents in ("Parent, Other", "Other, Parent"):
        check(inherited.replace("Parent, Other", parents) + pay,
              errors=("Child::@fee", "Parent::@fee", "Other::@fee"))
    check(inherited.replace("extends Parent, Other {}", "extends Parent { using Parent::@fee }") + pay, "")

    idle = (here / "Idle.cod").read_text()
    trace = "proc trace(n:UInt64) -> void { behave @print(n) }\n"
    (root / "Trace.cod").write_text('using symbol "std:io" @print;\nexport ' + trace)
    via = idle.replace("behave @print(self.x)", "trace(self.x)")
    overload = "proc trace(n:bool) -> void { behave @print(18:UInt64) }\nproc trace(n:UInt64) -> void {}\n"
    for program in (idle, idle.replace("behave @print(self.x);", "defer { behave @print(self.x) }"),
                    via.replace("data Leaf", trace + "data Leaf"),
                    'using "./Trace.cod" trace\n' + via):
        check(program, errors=("Free::action", "std:io::@print"))
        check(program.replace("cap Free;", "cap Free { using @print }"), "")
        entered = program.replace("cap Free;", "cap Free { using @print }").replace(
            "\n}\ndemo();", "\n    idle():void\n}\ndemo();")
        check(entered, "19")
    check(via.replace("data Leaf", overload + "data Leaf"), errors=("Free::action", "std:io::@print"))
    moved = idle.replace("behave @print(self.x); ", "").replace(
        "\n}\ndemo();", "\n    behave @print(idle())\n}\ndemo();")
    check(moved, "19")
    alias = idle.replace("@print", "@record").replace('"std:io" @record', '"std:io" @print as @record')
    check(alias, errors=("Free::action", "std:io::@print"))
    check(alias.replace("cap Free;", "cap Free { using @record }"), "")
    check(alias.replace("cap Free;", "cap Other { val @print:UInt64 }\ncap Free extends Other {}"),
          errors=("Free::action", "std:io::@print"))
    direct = idle.split("data Leaf")[0] + "Free::functor show() -> void { behave @print(19) }\n"
    check(direct, errors=("Free", "std:io::@print"))
    check(direct.replace("cap Free;", "cap Free { using @print }") + "show();\n", "19")

    # The two caps with each ceiling really differ. Switching a saved
    # selection to the other one fails even when there is no call.
    contracts = (here / "Contracts.cod").read_text()
    check(contracts, "82 47 47")
    declarations = contracts.split("    behave @print(x()")[0] + "}\ncompare();\n"
    check(declarations, "")
    for old, new in (("y = raw", "y = x"), ("b = raw", "b = a"),
                     ("action saved = a", "Quote::action saved = a")):
        check(declarations.replace(old, new), errors=("operand checking failed",))
    check(contracts.replace("action saved", "Price::action saved"), "82 47 47")
    check(contracts.replace("Free::action", "Missing::action"), errors=("error:",))
    check(contracts.replace("    effect @adjust <- 2:UInt64", ""), errors=("unproved",))
    bare = declarations.replace("}\ncompare();", "    behave @print(saved())\n}\ncompare();")
    check(bare, errors=("unproved",))
    check(bare.replace("saved()", "y()"), "41")

    bill = (here / "Bill.cod").read_text()
    check(bill, "1150 230")
    # Admission ignores the ambient supply. Invocation is never reached.
    idle = bill.split("    action saved")[0] + "}\ndemo();\n"
    check(idle, "")
    idle = idle.replace("    Price::action", "    effect @fee <- 2:UInt64\n    Free::action")
    check(idle, errors=("Free::action bill", "::@fee"))
    check(bill.replace("    effect @fee <- 2:UInt64;", ";"), errors=("unproved",))
    # Even an idle and silent selection has to prepare its receiver.
    factory = idle.replace(" * @fee", "").replace("price <- 115:UInt64", "price <- @fee")
    check(factory, "")
    check(factory.replace("    effect @fee <- 2:UInt64", ""), errors=("unproved",))

    read = (here / "Read.cod").read_text()
    check(read, "41")
    quiet = read.replace(" + number() + @draft.mark", "")
    check(quiet, "31")
    check(quiet.replace("    effect @draft = local", ""), errors=("unproved",))
    handler = "    effect Manifest::@reject = () => { return }"
    check(quiet.replace(handler, ""), errors=("Library.cod::Parsing::@reject",))
    check(quiet.replace("during(8:UInt64)", ";"), errors=("Library.cod::Parsing::@active",))
    check(quiet.replace("Manifest::action", "Parsing::action")
          .replace("    effect @draft = local", ""), "31")
    check(read.replace("Manifest::action", "Parsing::action").replace("return read()", "return 7:UInt64"),
          errors=("Parsing::action read", "::@draft"))
    check(read.replace("cap Manifest", "cap Silent {}\ncap Manifest")
          .replace("Manifest::action", "Silent::action").replace("return read()", "return 7:UInt64"),
          errors=("Silent::action read", "Library.cod::Parsing::@active"))

    procedure = (here / "Selected.cod").read_text()
    check(procedure, "41 41 41")
    silent = procedure.replace("number() + @draft.mark", "41:UInt64")
    check(silent, "41 41 41")
    check(silent.replace("    effect @draft = local", ""), errors=("unproved",))
    check(silent.replace(handler, ""), errors=("Library.cod::Parsing::@reject",))
    check(silent.replace("during(8:UInt64) {{ run() }}", "run()"),
          errors=("Library.cod::Parsing::@active",))
    check(procedure.split("proc run()")[0].replace("Manifest::functor", "Parsing::functor"),
          errors=("'Parsing'", "Use.cod::@draft"))

    # In this checked profile only the selected std:io procedure has
    # this UInt64 contract. Exercise the body, even in declaration mode.
    for suffix, name in (("", "@print"), (" as @record", "@record")):
        trace = ('using symbol "std:io" @print' + suffix + ';\n'
                 'proc show() -> void { behave ' + name + '(71) }\nshow();\n')
        check(trace, "71")
        check(trace.replace("71", "(71)"), "71")
        check(trace.replace("71", "71:UInt64"), "71")
        check(trace.replace("71", "-0"), "0")
        check(trace.replace("71", "-1"), errors=("range",))
        check(trace.replace("71", "71:Int64"), errors=("required type",))
    receive = """using symbol "std:io" @print
cap Empty;
data Leaf { amount:UInt64 }
const proc Leaf.(())(n:UInt8) -> UInt64 { return self.amount + n:UInt64 }
region Grammar {}
proc demo() -> UInt64 {
    own region g:Grammar <- make region {}
    Empty::action x = make Leaf in g { amount <- 41:UInt64 }
    action y = x
    return y(255)
}
behave @print(demo());
"""
    check(receive, "296")
    check(receive.replace("255", "255:UInt8"), "296")
    check(receive.replace("255", "256"), errors=("range",))
    check(receive.replace("255", "41:UInt64"), errors=("required type",))
    check(receive.replace("255", "-1"), errors=("range",))
    check(receive.replace("255", "-0"), "41")
    check(receive.replace("255", "(255)"), "296")
    branded = receive.replace("cap Empty;", "type Code =: UInt8\ncap Empty;").replace(
        "n:UInt8", "n:Code").replace("n:UInt64", "(n:UInt8):UInt64")
    check(branded.replace("255", "255:Code"), "296")
    check(branded, errors=("error:",))

    # One immutable plan over the actual parser session. Its declared cap
    # remains necessary even if the leaf returns a constant.
    plan = (here / "Plan.cod").read_text()
    check(plan, "1 8 7 2 8 7")
    # A stored entry receives a locator and controller. The local procedure
    # behind it still takes no implicit receiver and must run exactly once.
    tiny = (here / "StoredFunctor.cod").read_text()
    check(tiny, "41")
    check(tiny.replace("action x in g = readCopy", "Test::action x = make ℩ readCopy in g"), "41")
    instance = tiny.replace("action x in g = readCopy", "Test::action x = make readCopy in g {}")
    check(instance, "41")
    check(tiny.replace("cap Test {}", "cap Test { using @print }").replace(
        "return false", "defer { behave @print(8) }; behave @print(6); return false"), "6 8 41")
    check(tiny.replace("readCopy()", "readCopy(n:UInt64)"), errors=("outside",))
    check(tiny.replace("-> bool { return false", "-> UInt64 { return 71"), errors=("required type",))
    check(tiny.replace("cap Test {}", "cap Test {} cap Peer {}").replace(
        "with Test", "with Peer"), errors=("required type",))
    procedure = plan.replace("data Leaf { n:UInt64 }\nconst proc Leaf.(())()", "Manifest::functor readCopy()").replace(
        "self.n", "3:UInt64").replace("Manifest::action x = make Leaf in g { n <- 3:UInt64 }", "action x in g = readCopy")
    check(procedure, "1 8 7 2 8 7")
    check(procedure.replace("    effect @draft = local", ""), errors=("unproved",))
    saved = plan.replace("    own region input", "    action saved = g.plan.read\n    own region input").replace(
        "read(g.plan)", "saved()")
    check(saved, "1 8 7 2 8 7")
    for source in (plan, saved):
        silent = source.replace("    token(\"a\")\n    cut()\n    return self.n == @draft.bias", "    return false")
        silent = silent.split("    view second")[0] + "}\ntest();\n"
        check(silent, "0 7 7")
        check(silent.replace("    effect @draft = local", ""), errors=("unproved",))
        check(silent.replace("    effect Parsing::@reject = () => { behave @print(99); return }", ""),
              errors=("Parsing.cod::Parsing::@reject",))
        outside = silent.split("    during(")[0] + "    assert " + silent.split("        assert ")[1].splitlines()[0] + "\n}\ntest();\n"
        check(outside, errors=("Parsing.cod::Parsing::@active",))

    # Separate writable control. Save a read, replace both target and method,
    # move the graph, mutate the second receiver, and restore the first pair.
    swap = (here / "Replace.cod").read_text()
    answer = "41 73 79 41"
    check(swap, answer)
    check(swap.replace("saved = grammar.plan.read", "saved = (grammar.plan.read)"), answer)
    check(swap.replace("action saved = grammar.plan.read", "action prior = grammar.plan.read; action saved = (prior)"), answer)
    initial = swap.replace("data Leaf", "Manifest::functor choose() -> UInt64 { return 41 }\ndata Leaf").replace(
        "Manifest::action x = make Leaf in g { value <- 41:UInt64 }", "action x in g = choose")
    for original in (initial, swap):
        replacement = original.replace(
            "data Other", "Manifest::functor later() -> UInt64 { return 73 }\ndata Other").replace(
            "Manifest::action y = target", "action y in grammar = later")
        check(replacement, "41 73 73 41")
    check(initial, answer)
    check(swap.replace("action saved =", "Manifest::action saved ="), answer)
    check(swap.replace("action saved =", "action saved:[-> UInt64] with Manifest in grammar ="), answer)
    check(swap.replace("action saved =", "action original =").replace(
        "    ref target", "    action saved = original\n    ref target"), answer)
    copy = swap.replace("    grammar.plan.read = y", """    ref spare = make Plan in grammar { read = y }
    action next = spare.read
    grammar.plan.read = next""")
    check(copy, answer)
    check(copy.replace(" = next", " = spare.read"), answer)
    check(copy.replace("ref plan:Plan", "ref plan:const Plan"), errors=("writable place",))
    check(swap.replace("ref plan:Plan", "ref plan:const Plan"), errors=("writable place",))
    check(copy.replace("    action next = spare.read", "    own region h:Grammar <- build()\n    action next = h.plan.read"),
          errors=("actual owner",))
    check(swap.replace("    ref target", "    own region h:Grammar <- build()\n    ref target").replace(
        "make Other in grammar", "make Other in h"), errors=("actual owner",))
    check(swap.replace("-> UInt64] with", "-> UInt8] with"), errors=("required type",))
    check(swap.replace("return self.value", "behave @print(99); return self.value"), errors=("std:io::@print",))

    (root / "AliasCap.cod").write_text("export cap Family {}\n")
    check(swap.replace("cap Manifest {}", 'using "./AliasCap.cod" Family as Manifest\nusing "./AliasCap.cod" Family as Again')
          .replace("Manifest::action y", "Again::action y"), answer)
    other = swap.replace("cap Manifest {}", "cap Manifest {}\ncap Unique {}")
    check(other.replace("Manifest::action x", "Unique::action x"), errors=("required type",))
    check(other.replace("action saved =", "Unique::action saved ="), errors=("required type",))
    check(other.replace("action saved =", "action saved:[-> UInt64] with Unique in grammar ="), errors=("required type",))
    unused = other.split("    action fresh")[0] + "}\ndemo();\n"
    check(unused.replace("Manifest::action y", "Unique::action y"), errors=("required type",))
    crossed = unused.replace("cap Unique {}", """cap Unique {}
data Holder[owner H] { action read:[-> UInt64] with Unique in H }""").replace(
        "Manifest::action y", "Unique::action y").replace("    grammar.plan.read = y", """    ref spare = make Holder in grammar { read = y }
    action next = spare.read
    grammar.plan.read = next""")
    check(crossed, errors=("required type",))
    check(unused, "")

    cancelled = swap.replace("proc demo()", """using "std:exceptions" Exception
data Fault <: Exception { n:UInt64 }
proc cancel() -> ⊥ throws Fault {
    defer { behave @print(97) }
    throw Fault { n <- 73:UInt64 }
}
proc demo()""").replace("    grammar.plan.read = y", """    try { grammar.plan.read = cancel() }
    catch (e:const Fault) { behave @print(e.n) }""")
    check(cancelled, "97 73 41 41 41 41")

    # A missing supply at either call must fail even with no receiver demand.
    fee = swap.replace("cap Manifest {}", "val symbol @fee:UInt64;\ncap Manifest { using @fee }")
    check(fee.replace("    behave @print(saved())", "    effect @fee <- 1:UInt64\n    behave @print(saved())"), answer)
    for receipt in ("saved", "fresh"):
        check(fee.split("    behave @print(saved())")[0] + "    behave @print(" + receipt + "())\n}\ndemo();",
              errors=("unproved",))
    check(fee.split("    behave @print(saved())")[0] + "}\ndemo();", "")

    move = here.parents[1] / "level-3/fixity-expressions/observe_move.c"
    requests = here.parent / "owned-callables/observe.c"
    shared = here.parents[2] / "booter/shared"
    twice = tiny.replace("readCopy\n        plan = make Plan", """readCopy;
        action y in g = readCopy;
        ref spare = make Plan in g { read = y }
        plan = make Plan""").replace("    assert !g.plan.read()", "    assert !readCopy()\n    assert !g.plan.read()")
    for program, output, events in [(swap, answer, ["large move"]), (initial, answer, ["new", "large move"]),
                                    (instance, "41", []), (twice, "41", ["new", "reuse"])]:
        (root / "Use.cod").write_text(program)
        subprocess.run([tool, "Use.cod", "main.o"], cwd=root, check=True)
        subprocess.run([tool.parent / "clang", "-I" + str(shared), "-I" + str(shared / "include"),
                        "-DTRACE_MOVES", "-Wl,--wrap=mremap", "-Wl,--wrap=cod_lang_region_singleton",
                        "main.o", requests, move, lib / "libcod-runtime.a", "-o", "move"], cwd=root, check=True)
        observed = subprocess.run([root / "move"], cwd=root, capture_output=True, text=True, check=True)
        assert observed.stderr.splitlines() == events and observed.stdout.split() == output.split(), observed

    configured = (here / "Configured.cod").read_text()
    for gap in (" ", "\n        ", " # ready\n        ", "; "):
        for marker in ("::", " :: ", " # cap\n        :: # operation\n        "):
            change = configured.replace("in g\n        Parsing::action payload", "in g" + gap + "Parsing" + marker + "action payload")
            check(change.replace("return true\n    return", "return true" + gap + "return"), "41")
    for method in ("true", "false"):
        opposite = "false" if method == "true" else "true"
        check(configured.replace("make Body(" + method + ") in g", "make Body in g { note <- " + method + " }"), "41")
    check(configured.replace("make Body(true) in g", "make Body(true -> flag) in g"), "41")
    call = """using symbol "std:io" @print
type Parsing;
proc Parsing::action() -> void { behave @print(19) }
proc demo() -> void {
    Parsing::action()
    behave @print(7)
}
demo();
"""
    check(call, "19 7")


    for unsupported in ("note <- flag; ref alias = note", "note <- !flag"):
        check(configured.replace("note <- flag", unsupported), errors=(":16:35:", "ordinary construction"), hosted_status=2)
    flags = (here.parent / "ordinary-construction/RegionalBoolean.cod").read_text()
    check(flags, "91 1 91 1")
    check(flags.replace("defer { assert flag }", "assert flag").replace(
        "UnhandledDeferError", "AssertionFailedError"), "91 1 91 1")
    sys.path.insert(0, str(here.parent / "cap-operations"))
    from observe import observe, visits

    observe(build, tool, root / "Move.cod", flags, "91 1 91 1", visits("move", "move"), 2)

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
