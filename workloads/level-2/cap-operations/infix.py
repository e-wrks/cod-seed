"""Exercise the bundled operations and reject conflicting definitions on disposable copies."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from observe import observe, traced, visits

here = Path(__file__).resolve().parent
examples = here.parents[1] / "level-3"
build = Path(sys.argv[1]).resolve()
driver = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
imports = 'export import "./Operations.cod" { Monad, Alternative, (>>=), (<|>) }\n'
policy = (here / "Select.cod").read_text().split("\n", 1)[1]
width = (examples / "bind-widening/WidthBind.cod").read_text()
pick = (examples / "bind-loan/PickBind.cod").read_text()
boolean = (examples / "declarative/Booleans.cod").read_text()
checks = 0
unhandled = "this checked exception must be caught"


def check(source, trace="", error="", *, status=None, later=False, note=(), emit_object=False):
    global checks
    client.write_text(source)
    dest = work / str(checks)
    dest.mkdir()
    modes = ["--check-declarations", "--emit-c-provider", "--run"]
    if emit_object:
        modes.extend(["object", "--emit-bc"])
    for mode in modes:
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        if mode == "object":
            args = [tool, client, dest / "client.o"]
        if mode == "--emit-bc":
            args.append(dest / "client.bc")
        result = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, result, source)
        if error:
            for text in note:
                assert text in result.stderr, case
            if error == unhandled:
                assert result.stderr.count(unhandled) == 1, case
                status = 1 if mode in ("--run", "object", "--emit-bc") else 8
            assert result.returncode in ((status,) if status else (1, 2)) and error in result.stderr, case
            if later:
                assert "return expects UInt64, got bool" in result.stderr and result.stderr.count(": error:") == 2, case
            assert re.search(r"\.cod:\d+:\d+: error:", result.stderr), case
            assert not result.stdout and not list(dest.iterdir()), case
        else:
            assert result.returncode == 0 and not result.stderr, case
            assert result.stdout.split() == (trace.split() if mode == "--run" else []), case
            if mode == "--emit-c-provider":
                assert all((dest / ("cod_providers." + ext)).stat().st_size for ext in ("c", "h")), case
            if mode == "object":
                assert (dest / "client.o").stat().st_size, case
            if mode == "--emit-bc":
                assert (dest / "client.bc").stat().st_size, case


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    client = work / "__main__.cod"
    tool = driver
    missing = "missing fixity declaration"
    incorrect = "expected one matching standard fixity declaration"
    mismatch = "operand does not match"
    check(boolean, "0 1 1")
    check(boolean.replace("either(no, yes)", "either(yes, no)").replace("either(yes, no);\n    assert", "either(no, yes);\n    assert"), "1 0 1")
    check((examples / "boolean-retry/Fault.cod").read_text(), "1 2 9 11 21 41")
    # One direct receiver, three visits. The first and second throws leave
    # pending alone. A successful first child skips the second entirely.
    receiver = (examples / "boolean-retry/ReceiverExits.cod").read_text()
    trace = "1 2 9 11 31 61 41 11 31 12 32 82 41 11 31 1"
    stop, again = [line.rstrip(";") for line in receiver.splitlines() if "catch (" in line]
    catches = stop + "\n" + again
    assert receiver.count(catches) == 1
    check(receiver, trace, emit_object=True)
    check(receiver.replace(catches, again + "\n" + stop), trace, emit_object=True)
    check(receiver.split("    for (i in")[0] + "}\nexercise();\n", "1 2 9", emit_object=True)
    prefix = receiver[:receiver.index("tested()")]
    location = f":{len(prefix.splitlines())}:{len(prefix.splitlines()[-1]) + 1}: error:"
    for remaining in (stop, again):
        check(receiver.replace(catches, remaining), error=unhandled, emit_object=True, note=(location,))
    repeated = receiver.replace("throwing Again", "throwing Stop").replace("throw Again", "throw Stop")
    check(repeated.replace(catches, stop), trace.replace("82", "72"), emit_object=True)
    check(repeated.replace(catches, again), error=unhandled, emit_object=True)
    # Even on the first visit where Check throws, Next needs its supply.
    skipped = receiver.replace(".. 4:UInt64", ".. 2:UInt64")
    check(skipped.replace("effect @limit", "val unused"), error="supply is unproved", emit_object=True)
    check(skipped.replace(catches, stop), error=unhandled, emit_object=True)
    propagated = receiver.replace(catches, stop).replace("exercise() -> void", "exercise() -> void throws Again")
    propagated = propagated.removesuffix("exercise();\n") + """proc outer() -> void {
    try { exercise() }
    catch (second:const Again) { behave @print(second.marker + 60) }
}
outer();
"""
    check(propagated, "1 2 9 11 31 61 41 11 31 12 32 82", emit_object=True)
    # Cover the changed outward declaration too, isolating the missing
    # Again permission at tested() from the call to exercise().
    wrong = propagated.replace("throws Again", "throws Stop").replace("second:const Again", "second:const Stop")
    check(wrong, error=unhandled, emit_object=True, note=(location,))
    eligibility = (here / "Eligibility.cod").read_text()
    desk = eligibility + (examples / "boolean-retry/Desk.inc").read_text()
    check(desk, "51 52 53 0 51 52 53 1 51 52 59 1 51 52 53 0")
    skipped = desk.replace("@stock <- 1", "@stock <- 0")
    check(skipped, "51 0 51 0 51 0 51 0")
    check(skipped.replace("effect @on_duty <-", "val off <-"), error="supply is unproved")
    check((here / "BooleanOrChoice.cod").read_text(), "1 0 0 1 1")
    shutil.copy2(examples / "declarative/Alternatives.cod", work)
    check((examples / "declarative/Branches.cod").read_text(), "3 2 3 1 2")

    check('using "monad" { Monad, Alternative, (>>=), (<|>) }\n')
    no_proof = "no selected knowhow implementation"
    implicit = boolean.replace('using "monad" either', 'using "monad" (<|>)').replace(
        "either(no, yes)", "no <|> yes").replace("either(yes, no)", "yes <|> no")
    check(implicit, error=no_proof, note=("operation <|>", "Operations.cod::Alternative"))
    check(implicit.replace("(<|>)", "(<|>) as pick").replace("no <|> yes", "pick(no, yes)")
          .replace("yes <|> no", "pick(yes, no)"), error=no_proof,
          note=("operation pick", "Operations.cod::Alternative"))
    check(implicit.replace('using symbol', 'using "pcl/Rules.cod" Alternative\nusing symbol'), error=no_proof)
    check(width.replace("single >>= small", "seed >>= low"), error=no_proof,
          note=("operation >>=", "Operations.cod::Monad"))
    check(width.replace("single >>= small", "seed >>= small"), error=no_proof)
    check(width.split("    action exact")[0] + "    action unused = seed >>= low\n}\ndemo();\n",
          error=no_proof, note=("Operations.cod::Monad",))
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

    # The defining body refers to the same operation twice. These two
    # clients differ in whether they write the input types or qualify each
    # continuation independently. Neither client names the private pack.
    mixed = examples / "bind-passability"
    concrete = (mixed / "Concrete.cod").read_text()
    twice = (mixed / "Twice.cod").read_text()
    failure = (mixed / "Failure.cod").read_text()
    interrupt = failure[failure.index('using "std:exceptions"'):failure.index("region Arena")]
    unproved = "cannot prove this action handoff"

    for program in (concrete, twice):
        check(program, "1150 750")
        api = program.split("proc exercise()")[0]
        check(api)
        check(api.replace("Monad[M], owner G", "Monad[M], const owner G"), error=unproved)
        check(api.replace("read >>= score", "read >>= scale").replace("x >>= k", "x >>= h"), error=unproved)
        same = program.replace("8:UInt64", "5:UInt64").replace("2:UInt64", "5:UInt64")
        check(same, "1150 750")
        check(same.replace("spare = spare", "spare = original"), "150 1750")
        check(program.replace("Monad,", "Monad as Relay,").replace("Monad[M]", "Relay[M]"), "1150 750")

        # The receiver and both subsequent calls are cold at construction.
        report = next(line.rstrip(";") for line in program.splitlines() if "action report =" in line)
        marked = traced(program.replace(report + ";", report), report)
        for bits in (32, 64):
            moved = marked.replace("region Arena", "array Growth[UInt64]:UInt8\nregion Arena")
            moved = moved.replace("make region {}", f"make region(128:UInt64 -> capacity_hint, {bits}:UInt64 -> ptr_bits) {{}}")
            moved = moved.replace("    mark(2:UInt64):void;", """    mark(2:UInt64):void;
    const ref pad = make Growth(1048576:UInt64, 7:UInt8) in g;""")
            observe(build, tool, client, moved, "1150 750", visits(1, 2, "move", 10, 11, 20, 30, 10, 11, 20, 30), 1)
            if program == twice:
                grouped = moved.replace("twice(x,k,h)", "twice((x), ((k)), (h))")
                assert grouped != moved
                observe(build, tool, client, grouped, "1150 750",
                        visits(1, 2, "move", 10, 11, 20, 30, 10, 11, 20, 30), 1)
        fail = marked.split("    behave @print(report())")[0].replace("region Arena", interrupt + "region Arena")
        fail = fail.replace("(self.saved <- 7:UInt64):void", "(self.saved <- 7:UInt64):void; interrupt()")
        fail += """    val pending <- 41:UInt64;
    try { (pending <- report()):void } catch (bad:const UnhandledDeferError) { behave @print(91) };
    behave @print(pending)
    behave @print(spare.past)
}
exercise();
"""
        observe(build, tool, client, fail, "91 41 5", visits(1, 2, 10, 11))

    twin = concrete.replace("view Hit[owner N]", """view Twin[owner N] { val saved:UInt64, const ref root:const Tree in N }
view Hit[owner N]""")
    check(twin.split("proc exercise()")[0].replace("score:[view const Hit[G]", "score:[view const Twin[G]"), error=unproved)
    check(twice.replace("arg Q, B -> Q] action h:[Q", "arg P, B -> P] action h:[P"), "1150 750")
    check(twice.replace("X | Y | Z", "Z | X | Y | X"), "1150 750")
    for before, after in (("A -> P", "C -> P"), ("B -> Q", "A -> Q"), ("X | Y | Z", "X | Z")):
        check(twice.split("proc exercise()")[0].replace(before, after), error=unproved)

    # A later operand supplies placement only. The source carries its own
    # cap, and the configured method determines the continuation's input.
    rooted = (here / "Later.cod").read_text()
    expression = "readNote >>= message"
    for spelling in ("readNote", "make ℩ readNote in g", "producer"):
        sample = rooted.replace(expression, spelling + " >>= message")
        if spelling == "producer":
            sample = sample.replace("action note", "action producer in g = readNote; action note")
            check(sample.replace("producer >>= message", "((producer)) >>= (message)"),
                  "103 107 103", emit_object=True)
        check(sample, "103 107 103")
        check(sample.replace("Fee::action message", "action message:[UInt64 -> UInt64] with Fee in g"), "103 107 103")
    check(rooted.replace(expression, "(>>=)(message -> k, readNote -> x)"), "103 107 103")
    check(rooted.split("    effect Fee::@fee")[0] + "}\ndemo();")
    check(rooted.replace("n:UInt64)", "val n:UInt64)"), "103 107 103")
    check(rooted.replace("n + self.extra", "n + Fee::@fee"), "6 14 6")
    check(rooted.replace("action note = readNote >>= message", "action saved = message\n        action note = readNote >>= saved"),
          "103 107 103")
    wide = rooted.replace("readNote() -> UInt64 { return Fee::@fee", "readNote() -> UInt8 { return 255:UInt8")
    check(wide, "355 355 355")
    narrow = rooted.replace("n:UInt64)", "n:UInt8)").replace("n + self.extra", "(n:UInt64) + self.extra")
    check(narrow.split("    effect Fee::@fee")[0] + "}\ndemo();\nproc late() -> UInt64 { return false }\n",
          error=mismatch, status=8, later=True)
    check(rooted.replace("readNote()", "readNote(n:UInt64)"), error="outside the supported compiler profile")
    check(rooted.replace("Fee::functor", "functor").replace("return Fee::@fee", "return 8:UInt64"),
          error="outside the supported compiler profile")
    expired = rooted.replace("    effect Fee::@fee <- 3:UInt64\n    behave @print(g.plan.read());", "")
    check(expired, error="supply is unproved")
    check(expired.replace("return Fee::@fee", "return 8:UInt64"), error="supply is unproved")
    check(rooted.replace("Fee::functor", "cap Equal extends Fee {}\nEqual::functor"), error="no selected knowhow implementation")
    # Keep the function-only mapper and the established cap.
    mapper = "functor isEmpty(n:UInt64) -> bool { return n == 103:UInt64 }"
    mapped = (rooted.replace("Monad,", "Monad, (<&>),").replace("region Grammar", mapper + "\nregion Grammar")
              .replace("action read:[-> UInt64]", "action read:[-> bool]")
              .replace("behave @print(g.plan.read())", "behave @print(if (g.plan.read()) { 1:UInt64 } else { 0:UInt64 })")
              .replace(expression, f"({expression}) <&> isEmpty"))
    (work / "Mapper.cod").write_text("export " + mapper + "\n")
    for sample in (mapped, mapped.replace(mapper, 'using "./Mapper.cod" isEmpty')):
        check(sample, "1 0 1")
        check(sample.replace("(<&>),", "(<&>) as mapResult,").replace(
            f"({expression}) <&> isEmpty", f"mapResult({expression}, isEmpty)"), "1 0 1")
        check(sample.replace("    effect Fee::@fee <- 3:UInt64", ""), error="supply is unproved")
        check(sample.replace("region Grammar", "cap Equal extends Fee {}\nregion Grammar").replace(
            "with Fee in G", "with Equal in G"), error=mismatch)
        check(sample.replace("plan = make Plan in g { read = note }",
                             "action saved = note\n        plan = make Plan in g { read = saved }"), "1 0 1")
    check(mapped.replace("functor isEmpty", "Fee::functor isEmpty"), error=mismatch)
    check(mapped.replace("<&> isEmpty", "<&> make ℩ isEmpty in g"), "1 0 1")
    check(mapped.replace("isEmpty(n:UInt64)", "isEmpty(n:UInt8)").replace("103:UInt64", "103:UInt8"), error=mismatch)
    check(mapped.replace("functor isEmpty", "func isEmpty"), error="outside the supported compiler profile")
    local_map = (width.replace("Monad,", "Monad, (<&>),").replace("region Shop", mapper + "\nregion Shop")
                 .replace("action batch = full >>= large;",
                          "action batch = full >>= large; action mapped = batch <&> isEmpty; assert !mapped();"))
    check(local_map, "42 141 400")
    check(local_map.replace("own region g:", "own region h:Shop <- make region {};\n    own region g:")
          .replace("batch <&> isEmpty", "batch <&> make ℩ isEmpty in h"), error="actual owner disagrees")
    check(local_map.replace("action batch", "func alias = isEmpty; action batch")
          .replace("batch <&> isEmpty", "batch <&> alias"), error="outside the supported compiler profile")
    for program, answer in ((rooted, "103 107 103"), (mapped, "1 0 1")):
        marked = (program.replace("region Grammar", 'proc "C" mark(n:UInt64) -> UInt64;\narray Growth[UInt64]:UInt8\nregion Grammar')
                  .replace("return Fee::@fee", "mark(10:UInt64):void; return Fee::@fee")
                  .replace("return n +", "mark(20:UInt64):void; return n +")
                  .replace("    own region g:Grammar <- prepare()", """    mark(1:UInt64):void
    own region g:Grammar <- prepare();
    mark(2:UInt64):void
    const ref pad = make Growth(1048576:UInt64, 7:UInt8) in g"""))
        for bits in (32, 64):
            moved = marked.replace("make region g:Grammar {", f"make region(128:UInt64 -> capacity_hint, {bits}:UInt64 -> ptr_bits) g:Grammar {{")
            observe(build, tool, client, moved, answer, visits(1, 2, "move", 10, 20, 10, 20, 10, 20), 1)

    # A receiver can be silent. Its child cap still governs each use.
    # Check the same two applications without the forwarding helper.
    outer = "    effect Fee::@fee <- 3:UInt64;\n"
    read = "    behave @print(report());\n"
    inner = "    {{ effect Fee::@fee <- 7:UInt64; behave @print(report()) }};\n"
    scalar = width.split("    action exact")[0] + """    action prior = single >>= large;
    action report = prior >>= large;
"""
    for program in (scalar, concrete, twice):
        setup = program.split("    behave @print(report())")[0].replace(
            'using symbol', 'cap Fee extends Ordinary { val @fee:UInt64 }\nusing symbol').replace(
            "with Ordinary", "with Fee")
        reading = setup.replace("n + 100:UInt64", "n + Fee::@fee").replace("value * 10:UInt64", "value * 10:UInt64 + Fee::@fee")
        suffix = "}\ndemo();\n" if program == scalar else "}\nexercise();\n"
        check(setup + suffix)
        check(setup + read + suffix, error="supply is unproved")
        check(setup + inner + read + suffix, error="supply is unproved")
        check(setup + outer + read + inner + read + suffix, "241 241 241" if program == scalar else "1150 750 750")
        check(reading + outer + read + inner + read + suffix, "47 55 47" if program == scalar else "1153 757 753")
        if program == scalar:
            check(reading.replace("prior >>= large", "prior") + outer + read + inner + read + suffix, "44 48 44")
            continue
        check(setup.replace("using symbol", "cap Equal extends Fee {}\nusing symbol").replace(
            "with Fee in g = scaler", "with Equal in g = scaler") + suffix, error=mismatch, status=8)
        failure = setup.replace("    const ref scaler", "    own region other:Arena <- make region {}\n    const ref scaler")
        failure = failure.replace("Scale in g", "Scale in other").replace("with Fee in g = scaler", "with Fee in other = scaler")
        check(failure + suffix + "proc late() -> UInt64 { return false }\n",
              error="actual owner disagrees", status=8, later=True)
        failure = setup.replace("view Hit[owner N]", """view Twin[owner N] { val saved:UInt64, const ref root:const Tree in N }
view Hit[owner N]""").replace("item:const Hit[G]", "item:const Twin[G]").replace(
            "view const Hit[g]", "view const Twin[g]")
        check(failure + suffix + "proc late() -> UInt64 { return false }\n", error=mismatch, status=8, later=True)

    # Three different exits at one invocation. The handlers spell different
    # markers even though the thrown payloads are identical.
    exits = (here / "Exits.cod").read_text()
    helper = twice[twice.index("export proc twice("):twice.index("proc exercise()")]
    generic = exits.replace("(x >>= k) >>= h", "twice(x, k, h)").replace("proc demo()", helper + "proc demo()")
    handlers = [line for line in exits.splitlines() if "catch (bad:" in line]
    invocation = "try { behave @print(report()) }"
    # Group the operands independently of both operator grouping and
    # grouping the stored result. A direct call bypasses infix parsing.
    chain = "(x >>= k) >>= h"
    assert exits.count(chain) == 1
    for expression in ("((x) >>= k) >>= h", "(x >>= (k)) >>= h", "(x >>= k) >>= (h)",
                       "(>>=)((>>=)((x), k), h)"):
        check(exits.replace(chain, expression), "81 82 83 140", emit_object=True)
    grouped = exits.replace(chain, "(((x)) >>= (k)) >>= ((h))")
    check(grouped, "81 82 83 140", emit_object=True)
    for handler in handlers:
        check(grouped.replace(handler, ""), error=unhandled, emit_object=True)
    for program in (exits, grouped):
        foreign = program.replace("    action h:", "    own region other:Arena <- make region {}\n    action h:")
        check(foreign.replace("in g = make Finish in g", "in other = make Finish in other"),
              error="actual owner disagrees", emit_object=True)
    loans = pick.replace("read >>= plus", "(read) >>= (plus)").replace("read >>= change", "(read) >>= (change)")
    check(loans, "50 49 49 50 50 49", emit_object=True)
    check(loans.replace("-> ref UInt64", "-> ref const UInt64"), error="writable", status=8, emit_object=True)
    check(exits.replace("return n *", "return (n + 1:UInt64) *"), "81 82 83 150", emit_object=True)
    check(exits.replace("source.n <- i", "(source.n) <- i"), error="writable", emit_object=True)
    for program in (exits, generic):
        check(program, "81 82 83 140")
        check(program.split("    for (i in")[0] + "}\ndemo();\n")
        check(program.replace("\n".join(handlers), "\n".join(reversed(handlers))), "81 82 83 140")
        check(program.replace("action report =", "action saved =").replace(
            "    for (i in", "    action report = ((saved))\n    for (i in"), "81 82 83 140")
        check(program.replace(invocation, "try { " + invocation + handlers[0] + " }").replace(
            "\n" + handlers[0], ""), "81 82 83 140")
        propagated = program.split("    for (i in")[0].replace(
            "proc demo() -> void", "proc demo(n:UInt64) -> void throws Exception")
        propagated += """    source.n <- n
    try { behave @print(report()) }
    catch (bad:const ReadFailed) { behave @print(81) }
}
proc outer() -> void {
    for (i in 1:UInt64 .. 5:UInt64) {
        try { demo(i) }
        catch (bad:const AddFailed) { behave @print(82) }
        catch (bad:const ScaleFailed) { behave @print(83) }
        catch (bad:const Exception) { behave @print(0) }
    }
}
outer();
"""
        check(propagated, "81 82 83 140")
        check(program.replace(invocation, "try { defer { behave @print(99) }; behave @print(report()) }"),
              "81 82 83 140 99 99 99 99")
        for handler in handlers:
            check(program.replace(handler, ""), error=unhandled)
        repeated = program.replace("throwing AddFailed", "throwing ReadFailed").replace(
            "throw AddFailed", "throw ReadFailed").replace(handlers[1], "")
        check(repeated, "81 81 83 140")
        check(repeated.replace(handlers[0], ""), error=unhandled)
    for program in (exits, generic, grouped):
        charged = program.replace("region Arena", "cap Fee extends Ordinary { val @fee:UInt64 }\nregion Arena")
        charged = charged.replace("with Ordinary", "with Fee").replace("n * 10:UInt64", "n * 10:UInt64 + Fee::@fee")
        check(charged, error="supply is unproved", emit_object=True)
        check(charged.replace("    for (i in", outer + "    for (i in"), "81 82 83 143", emit_object=True)

    # This call needs no Monad. Its two witnesses describe the same
    # reception, with different modes in either order.
    receiving = examples / "two-formals"
    ordinary_decision = (receiving / "Decision.cod").read_text().replace(" where [const owner", " ∀[const owner")
    concrete_decision = (receiving / "Concrete.cod").read_text()
    decision = (receiving / "Decide.cod").read_text()
    answer = "50 50 49 1 50 49 49 0"
    check(ordinary_decision, answer)
    check(concrete_decision, error="generic call instantiation is outside")
    check(decision, answer)
    check(decision.replace("plus,change", "change,plus"), "50 49 49 1 50 50 49 0")
    check(decision.replace("plus,change", "change,change"), "50 50 49 1 50 50 49 0")
    check(decision.replace("arg Q, A -> Q] action k:[Q", "arg P, A -> P] action k:[P"), answer)
    check(decision.replace("self.current.value <- 49", "self.current.value <- 72"), "73 73 49 1 73 72 49 0")
    check(decision.replace("(self.post <- !self.post):void", "(self.post <- !self.post):void; return self.current.value"),
          "50 49 50 1 50 49 49 0")
    readonly = decision.replace("-> ref UInt64", "-> ref const UInt64")
    check(readonly.replace("plus,change", "plus,plus"), "50 49 49 1 50 49 49 0")
    later = "\nproc late() -> UInt64 { return false }\n"
    check(readonly.replace("exercise(false);", "") + later, error="writable", status=8, later=True)
    check(readonly.replace("plus,change", "change,plus").replace("exercise(true);", "") + later,
          error="writable", status=8, later=True)
    call = "    behave @print(decide(read,plus,change,pick.post));"
    check(decision.replace(call, call + "\n" + call), "50 50 50 49 0 50 50 49 50 1")
    other = "    const ref other = make Pick in g { current = old; next = next; post <- write };\n"
    check(decision.replace(call, other + call.replace("pick.post", "other.post")), "50 49 49 1 50 50 49 0")
    foreign = """    own region h:Arena <- make region {}
    const ref c = make Counter in h { value <- 41:UInt64 }
    const ref other = make Pick in h { current = c; next = c; post <- write }
"""
    check(decision.replace(call, foreign + call.replace("pick.post", "other.post")) + later,
          error="actual owner disagrees", status=8, later=True)
    for bad in ("return k(x())", "return f(saved)"):
        check(decision.split("proc exercise(")[0].replace("return k(saved)", bad), error=unproved)
    check(decision.replace("view A", "A"), error="requires a lexical record")
    charged = decision.replace("region Arena", "cap Fee extends Ordinary { val @fee:UInt64 }\nregion Arena")
    charged = charged.replace("with Ordinary", "with Fee")
    check(charged, error="supply is unproved")
    check(charged.replace(call, outer + call), answer)
    check(charged.replace(call, call + "\n" + outer), error="supply is unproved")
    check(charged.replace(call, "    {{ " + outer + call + " }};\n" + call), error="supply is unproved")
    check(charged.replace(call, outer + call).replace("n + 1:UInt64", "n + Fee::@fee"),
          "52 52 49 1 52 49 49 0")

    marked = decision.replace("region Arena", 'proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
    marked = marked.replace("    defer {", "    mark(10:UInt64):void; defer { mark(11:UInt64):void;")
    marked = marked.replace("{ return n +", "{ mark(20:UInt64):void; return n +")
    marked = marked.replace("    n <- n +", "    mark(30:UInt64):void; n <- n +")
    observe(build, tool, client, marked, answer, visits(10, 11, 30, 10, 11, 20))
    bad = marked.replace("region Arena", interrupt + "region Arena")
    bad = bad.replace("(self.post <- !self.post):void", "(self.post <- !self.post):void; interrupt()")
    bad = bad.replace(call, """    val pending <- 41:UInt64
    try { (pending <- decide(read,plus,change,pick.post)):void }
    catch (bad:const UnhandledDeferError) { behave @print(91) };
    behave @print(pending)""")
    observe(build, tool, client, bad, "91 41 49 49 1 91 41 49 49 0", visits(10, 11, 10, 11))

    for bits in (32, 64):
        moved = marked.replace("region Arena", "array Growth[UInt64]:UInt8\nregion Arena")
        moved = moved.replace("make region {}", f"make region(128:UInt64 -> capacity_hint, {bits}:UInt64 -> ptr_bits) {{}}")
        moved = moved.replace(call, "    const ref pad = make Growth(1048576:UInt64, 7:UInt8) in g;\n" + call)
        observe(build, tool, client, moved, answer, visits("move", 10, 11, 30, "move", 10, 11, 20), 2)
    check(charged.replace("region Arena", "cap Rate extends Fee {}\nregion Arena").replace(
        "with Fee in g = step", "with Rate in g = step").replace(call, outer + call) + later,
          error=mismatch, status=8, later=True)
    check(decision.replace("    const ref step", "    own region h:Arena <- make region {}\n    const ref step").replace(
        "make Add in g", "make Add in h").replace("with Ordinary in g = step", "with Ordinary in h = step") + later,
          error="actual owner disagrees", status=8, later=True)
    check(decision.replace(call, call.replace("pick.post", "true")), error=mismatch, status=8)

    # Only the mutation tests need a writable copy of the library.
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
    bundled = root.read_text()
    assert imports in bundled

    # These two bodies distinguish the chosen operand. They do not implement
    # parser retry. At rank 600 the choice groups before the bind at 500.
    pair = (here / "Pair.cod").read_text().replace("./Select.cod", "monad").replace(
        "(<|>)(first, second)", "first <|> second")
    combined = width.replace("Monad,", "Monad, Alternative, (<|>),")
    for second in (False, True):
        provider = policy.replace("return x", "return y") if second else policy
        root.write_text(bundled + provider)
        check(pair, "43 63" if second else "41 61")
        check(pair.replace("first <|> second", "(first <|> second)"), "43 63" if second else "41 61")
        bare = pair.replace("region Grammar", "Demand::functor readCopy() -> UInt64 { return 43:UInt64 }\nregion Grammar")
        bare = bare.replace("    Demand::action second = b\n", "")
        for operand in ("readCopy", "make ℩ readCopy in g"):
            check(bare.replace("second", operand), "43 43" if second else "41 61")
            check(bare.replace("first <|> second", operand + " <|> first"), "41 61" if second else "43 43")
        check(bare.replace("first <|> second", "readCopy <|> readCopy"), error="code 5")
        check(bare.replace("second", "readCopy").replace("Demand extends Policy {}", "Demand extends Policy { val @fee:UInt64 }"),
              error="supply is unproved")
        placed = bare.replace("region Grammar", "Demand::functor readRoute() -> UInt64 { return 45:UInt64 }\nregion Grammar")
        other = placed.replace("    action kept", "    own region h:Grammar <- make region {}\n    action kept")
        for owner in ("g", "h"):
            check(other.replace("kept = first <|> second", f"kept in {owner} = readCopy <|> readRoute"),
                  "45 45" if second else "43 43")
        check(other.replace("kept = first <|> second", "kept in h = first <|> readCopy"),
              error="actual owner disagrees")
        root.write_text(bundled + provider.replace("export cap Policy;", "").replace("Policy", "Ordinary"))
        for choice in ("full <|> full", "(full <|> full)"):
            check(combined.replace("single >>= large", choice + " >>= large"), "42 400 400")
        check(combined.replace("single >>= large", "full <|> (full >>= large)"), "42 400 400" if second else "42 300 400")
        check(combined.replace("single >>= large", "full <|> single >>= large"), error=mismatch)
        check(combined.replace("single >>= large", "full <|> (single >>= large)"), "42 141 400" if second else "42 300 400")

    root.write_text(bundled)
    for rank, operator in ((500, ">>="), (600, "<|>")):
        declaration = f"infix left {rank} ({operator})"
        child.write_text(operations.replace(declaration, ""))
        check(width, error=missing)
        child.write_text(operations.replace(declaration, declaration.replace("left", "right")))
        check(width, error=incorrect)
        child.write_text(operations.replace(declaration, declaration.replace(str(rank), str(rank + 1))))
        check(width, error=incorrect)
        child.write_text(operations)
        root.write_text(declaration + "\n" + bundled)
        check(width, error=incorrect)
        # A free procedure in the root has no standard operation identity.
        root.write_text(declaration + "\nexport proc (" + operator + ")(a:UInt64, b:UInt64) -> UInt64 { return a }\n")
        check('using "monad" (' + operator + ')\n', error=incorrect)
        root.write_text(bundled)

    # Changing a defining head and its clients consistently must not grant
    # an unrelated family the standard operator treatment.
    for head in ("Monad", "Alternative"):
        child.write_text(operations.replace(head, "Other"))
        root.write_text(bundled.replace(head, "Other"))
        check(width.replace(head, "Other"), error=incorrect)
    child.write_text(operations)
    (monad / "Other.cod").write_text(operations)
    check(width.replace("using symbol", 'using "monad/Other.cod" (>>=)\nusing symbol'), error="module selection failed")
    root.write_text(bundled.replace("Operations.cod", "Other.cod"))
    check(width, error=incorrect)

print(checks, "bundled infix and mutation commands passed")
