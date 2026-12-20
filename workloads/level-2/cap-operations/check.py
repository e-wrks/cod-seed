"""Check published cap requirements and unused providers before applying an operator."""
from itertools import permutations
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


def check(program, error="", trace="", *, notes=(), excluded=(), incomplete=False, budget=None, sites=()):
    global checks
    if 'using symbol "std:io" @print' not in program:
        program += '\nusing symbol "std:io" @print;\n'
    client.write_text(program + '\nbehave @print(77:UInt64);\n')
    dest = work / str(checks)
    dest.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        args = [tool, mode, client] if budget is None else [tool, "--max-diagnostics", str(budget), mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        result = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, program, result)
        if error:
            status = 2 if mode == "--run" and "knowhow signature" in error else 1
            if incomplete:
                status = 8
                if sites:
                    assert re.findall(r":\d+:\d+: error:", result.stderr) == sites, case
                    assert ("return expects UInt64, got bool" in result.stderr) == (budget != 1), case
            assert result.returncode == status and error in result.stderr, case
            assert re.search(r"\.cod:\d+:\d+: error:", result.stderr), case
            assert not result.stdout and not any(dest.iterdir()), case
            if notes:
                diagnostic = result.stderr.replace(str(work) + "/", "")
                assert result.stderr.count(": error:") == 1, case
                for note in notes:
                    assert diagnostic.count(note) == 1, (note, case)
                if "multiple selected knowhow" in error:
                    definitions = provider.read_text().splitlines()
                    for line in diagnostic.splitlines():
                        if ": note: candidate " in line:
                            name = line.split(": note: candidate ")[1]
                            number = definitions.index("export knowhow " + name.replace("Select.cod::", "") + " {") + 1
                            assert line.startswith(f"Select.cod:{number}:16:"), case
                for note in excluded:
                    assert note not in diagnostic, (note, case)
        else:
            assert not result.returncode and not result.stderr, case
            assert result.stdout.split() == (trace.split() + ["77"] if mode == "--run" else []), case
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

    pair = (here / "Pair.cod").read_text()
    provider = work / "Select.cod"
    provider.write_text(select)
    check(pair, trace="41 61")

    # A group must forward the complete selection after normal completion.
    # Keep the earlier unsupported raw receiver case separate.
    def groups(program, call, trace):
        assert program.count(call) == 1
        for expression in (f"({call})", f"(({call}))"):
            check(program.replace(call, expression), trace=trace)
        check(program.replace("= " + call, "= " + call + "; action retained = (kept)").replace(
            "@print(kept())", "@print(retained())"), trace=trace)

    for method, answer in ((select, "41 61"), (select.replace("return x", "return y"), "43 63")):
        provider.write_text(method)
        groups(pair, "(<|>)(first, second)", answer)
    provider.write_text(select)
    check(pair.replace("first, second", "first, (second)"), "required type")
    (work / "Facade.cod").write_text('export import "./Select.cod" { Policy, (<|>) }\n')
    check(pair.replace("Select.cod", "Facade.cod"), trace="41 61")
    check(pair.replace('using symbol', 'using "./Facade.cod" (<|>)\nusing symbol'), trace="41 61")
    check(pair.replace("first, second", "(<|>)(first, second), second"), trace="41 61")
    check(pair.replace("region Grammar", "Demand::functor read() -> UInt64 { return 71 }\nregion Grammar").replace(
        "Demand::action first = a", "action first in g = read;"), trace="71 71")
    check(pair.replace("region Grammar", "data Different {}\nconst proc Different.(())() -> bool { return true }\nregion Grammar").replace(
        "Demand::action second = b", "Demand::action second = make Different in g {}"), "required type")
    check(pair.replace("-> UInt64 { return self.n }", "-> bool { return self.n == 61:UInt64 }").replace(
        "behave @print(kept())", "behave @print(if (kept()) { 1:UInt64 } else { 0:UInt64 })"), trace="0 1")
    check(pair.replace("first, second", "second, first"), trace="43 63")
    check(pair.replace("first, second", "second -> y, first -> x"), trace="41 61")
    check(pair.replace("first, second", "first -> x, second -> x"), "more than once")
    check(pair.replace("first, second", "first -> w, second"), "no parameter with this label")
    check(pair.replace("extends Policy ", ""), "no selected knowhow")
    # The implementation's private names are absent from the call.
    provider.write_text(select.replace("y:", "other:").replace("return x", "return other"))
    check(pair.replace("first, second", "first -> x, second -> y"), trace="43 63")
    check(pair.replace("first, second", "first -> x, second -> other"), "no parameter with this label")
    provider.write_text(select)
    demand = pair.replace("cap Demand extends Policy {}", """val symbol @draft:UInt64;
cap Demand extends Policy { using @draft }""")
    check(demand, "unproved")
    check(demand.replace("    behave @print(kept())", "    effect @draft <- 1:UInt64\n    behave @print(kept())", 1),
          trace="41 61")
    check(demand.split("    behave @print")[0] + "}\ndemo();")
    check(pair.replace("    ref a", "    own region h:Grammar <- make region {}\n    ref a").replace(
        "make Leaf in g", "make Leaf in h", 1), "owner")
    check(pair.replace("region Grammar", "cap Peer extends Policy {}\nregion Grammar").replace(
        "Demand::action first", "Peer::action first"), "no selected knowhow")
    diamond = pair.replace("cap Demand extends Policy {}", """cap Left extends Policy {}
cap Right extends Policy {}
cap Demand extends Left, Right {}""")
    check(diamond, trace="41 61")
    # A client need not select the ancestor by name. Its canonical
    # defining declaration survives the provider's local alias.
    (work / "Parent.cod").write_text("export cap Root {}\nexport cap Child extends Root {}\n")
    provider.write_text(select.replace("export cap Policy;",
        'import "./Parent.cod" { Root as Policy }\nexport import "./Parent.cod" Child'))
    check(pair.replace("Policy", "Child"), trace="41 61")

    # The same exported fee can arrive by both inheritance and
    # inclusion. Its defining module determines the required supply.
    provider.write_text(select.replace("export cap Policy;",
        "export val symbol @fee:UInt64;\nexport cap Policy { using @fee }"))
    (work / "Other.cod").write_text("export val symbol @fee:UInt64;\n")
    for symbol in ("@fee", "@fee as @extra"):
        name = symbol.split()[-1]
        paid = pair.replace("cap Demand extends Policy {}",
            f'using symbol "./Select.cod" {symbol};\ncap Demand extends Policy {{ using {name} }}')
        check(paid, "unproved")
        paid = paid.replace("    behave @print(kept())", f"    effect {name} <- 1:UInt64\n    behave @print(kept())", 1)
        check(paid, trace="41 61")
        for spelling in dict.fromkeys((name, "@fee")):
            check(paid.replace(f"effect {name}", f"effect Demand::{spelling}"), trace="41 61")
        check(paid.replace(f"using {name} }}", "using Policy::@fee }"), trace="41 61")
        check(paid.replace("extends Policy ", ""), "no selected knowhow")
        check(paid.replace('symbol "./Select.cod"', 'symbol "./Other.cod"'), "unproved")
        check(paid.replace(f"using {name} }}", f"using {name}, using {name} }}"), trace="41 61")

        duplicate = paid.replace(f"using {name} }}", f"using {name}, export val {name}:UInt64 }}")
        check(duplicate.replace(f"effect {name}", f"effect Demand::{name}"), "distinct visible",
              notes=(f"Demand::{name} -> Select.cod::@fee", f"Demand::{name} -> __main__.cod::Demand::{name}"))
        # Two separate origins with one spelling require both, independent
        # of whether they enter by inclusion or inheritance.
        added = paid.replace('symbol "./Select.cod"', 'symbol "./Other.cod"')
        check(added.replace("    action kept", "    effect Policy::@fee <- 2:UInt64\n    action kept"),
              trace="41 61")

    # Both implementations have the same operation identity. The more
    # specific provider keeps y even for a caller one generation down.
    second = select[select.index("export knowhow"):].replace("Policy", "Other").replace("return x", "return y")
    two = pair.replace("Policy,", "Policy, Other,").replace("extends Policy {}", "extends Policy, Other {}")
    for parent in ("", " extends Policy"):
        heads, first = select.split("export knowhow", 1)
        head = heads + "export cap Other" + parent + " {}\n"
        for methods in ("export knowhow" + first + second, second + "export knowhow" + first):
            provider.write_text(head + methods)
            check(pair.replace("Policy,", "Other,").replace("Demand::", "Other::").replace(
                "cap Demand extends Policy {}", ""), trace="43 63")
            if parent:
                check(two, trace="43 63")
            else:
                check(two, "multiple selected knowhow")

    # A provider must check before any client chooses concrete A or B.
    # Keep every control idle, including those that could coincide at use.
    ordinary = (here / "Ordinary.cod").read_text()
    check(ordinary)
    for original, edit in [
        ("Bound", "Composition"),
        ("first = source\n    next = continuation", "next = continuation\n    first = source"),
        ("X | Y", "Y | X | Y"),
        ("K", "Formals"),
        ("Ordinary", "Another"),
        ("continuation", "transform"),
    ]:
        assert original in ordinary
        check(ordinary.replace(original, edit))
    check(ordinary.replace("arg P, A -> P", "arg Q, A -> Q").replace("[P -> B]", "[Q -> B]"))
    for original, edit in [
        ("A -> P", "B -> P"),
        ("-> action[-> B]", "-> action[-> A]"),
        ("Bound(x, k)", "Bound(k, x)"),
        ("Bound(x, k)", "Bound(x, x)"),
        ("first = source", "first = continuation"),
        ("next = continuation", "next = source"),
        ("first:[-> A]", "first:[-> B]"),
        ("next:[K... -> B]", "next:[K... -> A]"),
        ("source:[-> A]", "source:[-> B]"),
        ("-> ref Bound[A, K, B", "-> ref Bound[B, K, A"),
        ("self.next(self.first())", "self.first(self.next())"),
        ("self.next(self.first())", "self.first()"),
        ("X | Y {", "X {"),
    ]:
        assert original in ordinary
        check(ordinary.replace(original, edit), "knowhow signature")

    for location in ("first = source", "return self.next", "return make Bound"):
        check(ordinary.replace(location, "behave @print(73:UInt64)\n        " + location),
              "knowhow signature")
    check(ordinary.replace("export cap Ordinary;", "export cap Ordinary;\ncap Other;").replace(
        "next:[K... -> B] with Ordinary", "next:[K... -> B] with Other"), "knowhow signature")
    for change in ("next:[-> B]", "next:[A, K... -> B]", "next:[K... -> B]"):
        field = change + " with Ordinary throwing " + ("X" if change == "next:[K... -> B]" else "Y")
        check(ordinary.replace("next:[K... -> B] with Ordinary throwing Y", field), "knowhow signature")

    # The two parents remain incomparable after excluding the more
    # distant ancestor. Provider order cannot decide which notes appear.
    headers = heads + "export cap Near extends Policy {}\nexport cap Side {}\n"
    policy = "export knowhow" + first
    near = policy.replace("Policy", "Near")
    side = policy.replace("Policy", "Side")
    client_text = pair.replace("Policy,", "Near, Side,").replace(
        "cap Demand extends Policy {}", "cap Join extends Near, Side {}\ncap Demand extends Join {}")
    ambiguous = "multiple selected knowhow"
    common = ("demand Alternative[Demand]", "Demand extends Join",
              "Join extends Select.cod::Side", "Join extends Select.cod::Near",
              "candidate Alternative[Select.cod::Side]")
    for methods in permutations((side, policy, near)):
        provider.write_text(headers + "".join(methods))
        check(client_text, ambiguous, notes=common + ("candidate Alternative[Select.cod::Near]",),
              excluded=("candidate Alternative[Select.cod::Policy]", "Near extends Select.cod::Policy"))
    provider.write_text(headers + policy + side)
    check(client_text, ambiguous, notes=common + ("candidate Alternative[Select.cod::Policy]",
                                                "Near extends Select.cod::Policy"))
    provider.write_text(headers + near + side + policy)
    check(client_text.replace("Near, Side,", "Near, Side, Policy,").replace("cap Join extends Near", "cap Join extends Policy, Near"),
          ambiguous, notes=common, excluded=("Join extends Select.cod::Policy",))

    # Three genuinely maximal providers, and an imported join whose
    # immediate parents were never selected by name in the client.
    provider.write_text(headers + "export cap Third {}\n" + near + side + side.replace("Side", "Third"))
    check(client_text.replace("Side,", "Side, Third,").replace("extends Join {}", "extends Join, Third {}"),
          ambiguous, notes=common + ("candidate Alternative[Select.cod::Third]", "Demand extends Select.cod::Third"))
    exported = headers + "export cap Join extends Near, Side {}\n"
    remote = pair.replace("Policy", "Join")
    provider.write_text(exported + side + near + policy)
    check(remote, ambiguous, notes=("Demand extends Select.cod::Join",
          "Select.cod::Join extends Select.cod::Near", "Select.cod::Join extends Select.cod::Side"))
    explicit = side.replace("Side", "Join").replace("return x", "return y")
    for methods in (explicit + near + side, near + explicit + side, near + side + explicit):
        provider.write_text(exported + methods + policy)
        check(remote.replace("first, second", "second -> y, first -> x"), trace="43 63")

    # Use the original caller inputs with just a direct operation call
    # and the local implementation route. Leave the live root untouched.
    (work / "Ordinary.cod").write_text(ordinary)

    def caller(path):
        original = (here.parents[1] / "level-3" / path).read_text()
        body, count = re.subn(r"(\w+) >>= (\w+)", r"(>>=)(\1, \2)", original.split("\n", 1)[1])
        assert count == (3 if "WidthBind" in path else 2)
        return 'using "./Ordinary.cod" { Ordinary, (>>=) }\n' + body

    width = caller("bind-widening/WidthBind.cod")
    check(width, trace="42 141 400")
    for grouped in ("((>>=)(single, large))", "(((>>=)(single, large)))", "(prior)"):
        text = width.replace("(>>=)(single, large)", grouped)
        if grouped == "(prior)":
            text = text.replace("    action wider", "    action prior = (>>=)(single, large);\n    action wider")
        check(text, trace="42 141 400")
    check(width.replace("single, large", "(single), large"), "required type")
    high = width.replace("41:UInt8", "255:UInt8").replace("300:UInt64", "4294967297:UInt64")
    check(high, trace="256 355 4294967397")
    check(width.replace("single, small", "small -> k, single -> x").replace(
        "single, large", "large -> k, single -> x"), trace="42 141 400")
    check(width.replace("    behave @print(batch())", """    behave @print(batch())
    seed.n <- 255:UInt8
    behave @print(wider())
    behave @print(exact())"""), trace="42 141 400 355 256")
    check(width.split("    behave @print")[0] + "}\ndemo();")
    narrow = width.replace("300:UInt64", "41:UInt64")
    for site in ("    action exact", "    behave @print(exact())"):
        check(narrow.replace(site, "    action unused = (>>=)(full, small);\n" + site), "required type", incomplete=True)
    check(narrow.replace("action large:[UInt64", "action large:[UInt8"), "required type")
    check(width.replace("full, large", "full, single"), "outside the supported compiler profile")
    check(width.replace("single, small", "small, single"), "required type")
    check(width.replace("single, large", "single, large -> next"), "label")
    check(width.replace("    const ref high", "    own region h:Shop <- make region {}\n    const ref high")
          .replace("Large in g", "Large in h").replace("with Ordinary in g = high", "with Ordinary in h = high"), "owner")

    paid = width.replace("region Shop", "cap Fee extends Ordinary { val @fee:UInt64 }\nregion Shop")
    paid = paid.replace("with Ordinary", "with Fee")
    check(paid.split("    behave @print")[0] + "}\ndemo();")
    check(paid, "supply is unproved")
    check(paid.replace("    behave @print(exact())",
                       "    effect Fee::@fee <- 3:UInt64\n    behave @print(exact())"), trace="42 141 400")
    check(width.replace("return self.n", "behave @print(71); return self.n"), "cap omits")
    check(width.replace("with Ordinary in g", "in g"), "no selected knowhow")
    check(width.replace("Large.(())(n:UInt64)", "Large.(())(n:UInt64, m:UInt64)")
          .replace("action large:[UInt64 ->", "action large:[UInt64, UInt64 ->"), "outside the supported")

    # The binding stays fixed. Mutability belongs to the selected target.
    loan = caller("bind-loan/PickBind.cod")
    plain = (here.parents[1] / "level-3/bind-loan/PickLoan.cod").read_text()
    check(plain.replace("where [const owner G]", "∀[const owner G]"), trace="50 49 49 50 50 49")
    check(loan, trace="50 49 49 50 50 49")
    preview = "    action preview = (>>=)(read, plus);"
    commit = "    action commit = (>>=)(read, change);"
    plans = preview + "\n" + commit
    assert plans in loan
    check(loan.replace(plans, commit + "\n" + preview), trace="50 49 49 50 50 49")
    check(loan.replace("(read, plus)", "(plus -> k, read -> x)").replace(
        "(read, change)", "(change -> k, read -> x)"), trace="50 49 49 50 50 49")
    check(loan.replace("self.current = self.next", "self.current = self.next; return self.current.value"),
          trace="50 49 49 50 49 50")

    unused = loan.split("    if (write)")[0] + "}\nexercise(false);"
    check(unused)
    only_read = loan.split("    action preview")[0]
    check(only_read + "    ref got = read()\n    behave @print(got)\n}\nexercise(false);", trace="49")
    frozen = only_read.replace("    action read:", "    const ref frozen:const Pick in g = pick\n    action read:")
    check(frozen.replace("in g = pick;", "in g = frozen;") + "}\nexercise(false);", "writable")
    readonly = unused.replace("-> ref UInt64", "-> ref const UInt64")
    check(readonly.replace(commit, "    behave @print(preview())"), trace="50")
    check(readonly, "writable", incomplete=True)
    check(unused.replace("-> ref UInt64 in G", "-> ref const UInt64 in G"), "required type")
    check(unused.replace("    action change:", "    own region other:Arena <- make region {}\n    action change:")
          .replace("[ref UInt64 in g ->", "[ref UInt64 in other ->"), "owner disagrees")

    # Cleanup writes remain visible but a failed reception must skip both continuations.
    # Use the same ordinary checked failure as the earlier passability caller.
    source = (here.parents[1] / "level-3/bind-passability/Failure.cod").read_text()
    helper = source[source.index('using "std:exceptions"'):source.index("region Arena")]
    stopped = loan.replace("region Arena", helper + "region Arena")
    stopped = stopped.replace("self.current = self.next", "self.current = self.next; interrupt()")
    stopped = stopped.replace("    if (write)", "    val pending <- 41:UInt64;\n    try { if (write)")
    stopped = re.sub(r"behave @print\(((?:preview|commit)\(\))\)", r"(pending <- \1):void", stopped)
    stopped = stopped.replace("    behave @print(old.value)", """    } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);
    behave @print(old.value)""")
    check(stopped, trace="91 41 49 49 91 41 49 49")

    scalar = only_read[:only_read.index("    defer")].replace("-> ref UInt64 in G", "-> UInt64")
    scalar += "    return self.current.value\n" + only_read[only_read.index("}\ndata Add"):]
    check(scalar.replace("-> ref UInt64 in g", "-> UInt64") +
          "    behave @print(read())\n}\nexercise(false);", trace="41")
    check(only_read + "    ref got = read(); behave @print(change(got))\n}\nexercise(false);", trace="50")
    check(only_read + "    ref got = read(); got <- 73:UInt64; behave @print(old.value)\n}\nexercise(false);",
          trace="73")
    check(only_read.replace("-> ref UInt64 in g", "-> ref const UInt64 in g") +
          "    ref got = read(); got <- 73:UInt64\n}\nexercise(false);", "writable")
    check(loan.replace("    defer {", "    const ref extra = make Counter in G { value <- 7:UInt64 }\n    defer {"),
          "const owner cannot supply allocation")
    check(loan.replace("    if (write)", "    old.value <- 129:UInt64\n    if (write)").replace(
        "self.current.value <- 49:UInt64;", "self.current.value <- self.current.value + 8:UInt64;"),
        trace="138 137 49 138 138 49")

    # The first error names the supplied continuation, even with labels.
    # A dependent invocation supplies no result. Keep a separate bad return.
    late = "\nproc wrong() -> UInt64 { return false }\n"
    invalid = loan.replace("-> ref UInt64 in g", "-> ref const UInt64 in g")
    for program, args, k, reason in [
        (narrow.replace("single, small", "full, small"), "full, small", "small", "required type"),
        (invalid, "read, change", "change", "writable"),
    ]:
        x = args.split(",")[0]
        for order in (args, f"{k} -> k, {x} -> x"):
            bad = program.replace(args, order) + late
            lines = bad.splitlines()
            row = next(i for i, line in enumerate(lines) if f"(>>=)({order})" in line)
            first = f":{row + 1}:{lines[row].index(k) + 1}: error:"
            last = f":{len(lines)}:{lines[-1].index('false') + 1}: error:"
            for budget in (None, 1, 2):
                check(bad, reason, incomplete=True, budget=budget, sites=[first] if budget == 1 else [first, last])

    # Record visits from the caller and the original methods. The provider
    # and its published permissions are identical in all runs.
    def marked(text):
        return (text.replace("region Arena", 'proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
                .replace("    defer {", "    mark(10:UInt64):void; defer { mark(11:UInt64):void;")
                .replace("{ return n +", "{ mark(20:UInt64):void; return n +")
                .replace("    n <-", "    mark(30:UInt64):void; n <-")
                .replace(plans, "    mark(1:UInt64):void;\n" + plans + "\n    mark(2:UInt64):void;"))

    def linked(text, answer, visits, moves=0):
        client.write_text(text)
        obj = work / "client.o"
        exe = work / "client"
        examples = here.parents[1] / "level-3"
        subprocess.run([tool, "--emit-c-provider", client, work], check=True)
        subprocess.run([tool, client, obj], check=True)
        subprocess.run([build / "bin/clang", "-O1", "-I", work, "-DTRACE_MOVES",
                        "-Wl,--wrap=mremap", "-Wl,--wrap=cod_lang_region_reserve",
                        examples / "fixity-expressions/observe_move.c",
                        examples / "action-invocation-and-dispatch/reserve.c",
                        examples / "bind-passability/visit.c", work / "cod_providers.c",
                        obj, build / "lib/libcod-runtime.a", "-o", exe], check=True)
        run = subprocess.run([exe], text=True, capture_output=True, check=True)
        assert run.stdout.split() == answer.split(), run
        events = run.stderr.splitlines()
        assert [e for e in events if not e.startswith("requests ")] == visits, run
        print(next(e for e in events if e.startswith("requests ")), "moves", moves)

    def visits(*steps):
        return ["large move" if s == "move" else f"visit {s}" for s in steps]

    linked(marked(loan), "50 49 49 50 50 49", visits(1, 2, 10, 11, 20, 1, 2, 10, 11, 30))
    linked(marked(stopped), "91 41 49 49 91 41 49 49", visits(1, 2, 10, 11) * 2)
    for bits in (32, 64):
        moved = marked(loan).replace("region Arena", "array Growth[UInt64]:UInt8\nregion Arena")
        moved = moved.replace("make region {}", f"make region(128:UInt64 -> capacity_hint, {bits}:UInt64 -> ptr_bits) {{}}")
        moved = moved.replace("    if (write)", """    const ref block = make Growth(1048576:UInt64, 7:UInt8) in g;
    if (write)""")
        linked(moved, "50 49 49 50 50 49", visits(1, 2, "move", 10, 11, 20, 1, 2, "move", 10, 11, 30), 2)

    # Same bits in distinct trees. Two different owner formals can
    # still refer to the same owner and even the same target.
    identity = (here / "TreeIdentity.cod").read_text()
    check(identity, trace="100 0 0")
    check(identity.replace("a is b", "a is not b"), trace="0 100 100")
    shared = identity.replace("Tree in H", "Tree in G").replace(", const owner H", "")
    check(shared.split("    own region h:")[0] + "}\ndemo();", trace="100 0")
    check(shared, "owner")

    direct = (here.parents[1] / "level-3/bind-passability/Direct.cod").read_text().replace("where [", "∀[")
    check(direct, trace="1150 750")
    check(direct.replace("picked -> root", "self.chosen -> root"), trace="1150 750")

    # Compare explicit reception with two concrete calls. The original
    # helper is kept for a separate generic and infix check.
    source = (here.parents[1] / "level-3/bind-passability/Concrete.cod").read_text()
    prefix = 'using "./Ordinary.cod" { Ordinary, (>>=) }\n' + source.split("\n", 1)[1].split("proc scoreAndScale(")[0]
    prefix += source[source.index("proc exercise("):source.index("    action report =")]
    body = """    view item := x()
    behave @print(h(k(item)))
    view other := x()
    behave @print(h(k(other)))
    spare.past <- 9:UInt64
    behave @print(h(k(item)))
}
exercise();
"""
    explicit = prefix + body
    check(explicit, trace="1150 750 1190")
    equal = explicit.replace("past <- 2:UInt64", "past <- 5:UInt64").replace("past <- 8:UInt64", "past <- 5:UInt64")
    check(equal, trace="1150 750 1190")
    check(equal.replace("spare = spare", "spare = original"), trace="150 1750 190")
    check(prefix + "}\nexercise();")
    twin = "view Twin[owner N] { val saved:UInt64, const ref root:const Tree in N }\n"
    different = explicit.replace("data Reader", twin + "data Reader")
    split = explicit.replace("    action x:", "    own region o:Arena <- make region {}\n    action x:")
    for slot in ("-> Hit[g]", "view const Hit[g]"):
        check(different.replace(slot, slot.replace("Hit", "Twin")), "required type")
        check(split.replace(slot, slot.replace("[g]", "[o]")), "owner disagrees")
    other = different.replace("view item:const Hit[G]", "view item:const Twin[G]").replace(
        "view const Hit[g]", "view const Twin[g]")
    check(other, "required type")

    # This ordinary helper receives the original receiver and the same
    # view role. The receiver must forward its controller as an owner view.
    def forwarded(text):
        method = text.index("proc (const Inspect")
        start = text.index("    val tag <-", method)
        end = text.index("\n}", start)
        formal = "proc score(view item:const Hit[G], s:const Inspect in G) -> UInt64 ∀[const owner G] {\n"
        return (text[:method] + formal + text[start:end].replace("self.spare", "s.spare") + "\n}\n" +
                text[method:start] + "    return score(item, self)" + text[end:])

    check(forwarded(explicit), trace="1150 750 1190")
    check(explicit.replace("    val tag <-", "    const ref extra = make Tree in G { past <- 2:UInt64 }\n    val tag <-"),
          "const owner cannot supply allocation")
    split = explicit.replace("    action k:", """    own region s:Arena <- make region {}
    const ref far = make Tree in s { past <- 5:UInt64 }
    const ref away = make Inspect in s { spare = far }
    action k:""").replace("Hit[g] -> UInt64] with Ordinary in g = inspector", "Hit[s] -> UInt64] with Ordinary in s = away")
    check(split, "owner disagrees")

    chain = prefix + """    action one = (>>=)(x,k)
    action both = (>>=)(one,h)
    behave @print(both())
    behave @print(both())
}
exercise();
"""
    check(chain, trace="1150 750")
    for before, after in (("(>>=)(x,k)", "((>>=)(x,k))"), ("one,h", "(one),h"),
                          ("(>>=)(one,h)", "((>>=)(one,h))")):
        check(chain.replace(before, after), trace="1150 750")
    check(forwarded(chain), trace="1150 750")
    check(chain.replace("x,k", "k -> k, x -> x").replace("one,h", "h -> k, one -> x"), trace="1150 750")

    check(chain.replace("    action one = (>>=)(x,k)\n    action both = (>>=)(one,h)",
                        "    action both = (>>=)((>>=)(x, k), h)"), trace="1150 750")
    check(chain.replace("data Reader", twin + "data Reader").replace(
        "view item:const Hit[G]", "view item:const Twin[G]").replace(
        "view const Hit[g]", "view const Twin[g]"), "required type", incomplete=True)
    check(explicit.replace("self.chosen -> root", "temporary -> root").replace(
        "    return { self.saved", "    const ref temporary = make Tree { past <- 41:UInt64 }\n    return { self.saved"),
        "code 5")
    check(chain.replace("(self.saved <- 7:UInt64):void",
                        "self.saved <- 7:UInt64; return { self.saved -> saved, self.chosen -> root }"),
          trace="720 750")

    def traced(text, boundary):
        return (text.replace("region Arena", 'proc "C" mark(n:UInt64) -> UInt64;\nregion Arena')
                .replace("    defer {", "    mark(10:UInt64):void; defer { mark(11:UInt64):void;")
                .replace("    val tag <-", "    mark(20:UInt64):void; val tag <-")
                .replace("{ return value *", "{ mark(30:UInt64):void; return value *")
                .replace("    action x:", "    mark(1:UInt64):void; action x:")
                .replace(boundary, boundary + ";\n    mark(2:UInt64):void;"))

    # One move after the first delivery and another between construction
    # and the first bound invocation. A repeated read keeps its target.
    for text, separator, trace, order in [
        (explicit, "    view item := x()", "1150 750 1190",
         visits(1, 10, 11, 2, "move", 20, 30, 10, 11, 20, 30, 20, 30)),
        (chain, "    action both = (>>=)(one,h)", "1150 750",
         visits(1, 2, "move", 10, 11, 20, 30, 10, 11, 20, 30)),
    ]:
        tracked = traced(text, separator)
        for bits in (32, 64):
            moved = tracked.replace("region Arena", "array Growth[UInt64]:UInt8\nregion Arena")
            moved = moved.replace("make region {}", f"make region(128:UInt64 -> capacity_hint, {bits}:UInt64 -> ptr_bits) {{}}")
            moved = moved.replace("    mark(2:UInt64):void;", """    mark(2:UInt64):void;
    const ref pad = make Growth(1048576:UInt64, 7:UInt8) in g;""")
            linked(moved, trace, order, 1)

        stop = tracked.split("    mark(2:UInt64):void;")[0].replace("    view item := x();", "")
        stop = stop.replace("region Arena", helper + "region Arena")
        stop = stop.replace("(self.saved <- 7:UInt64):void", "(self.saved <- 7:UInt64):void; interrupt()")
        invoke = "view item := x(); (pending <- h(k(item))):void" if text == explicit else "(pending <- both()):void"
        stop += """    mark(2:UInt64):void;
    val pending <- 41:UInt64;
    try {
        """ + invoke + """
    } catch (bad:const UnhandledDeferError) { behave @print(91) };
    behave @print(pending)
    behave @print(spare.past)
}
exercise();
"""
        plain = stop.replace('proc "C" mark(n:UInt64) -> UInt64;\n', "")
        check(re.sub(r"mark\(\d+:UInt64\):void; *", "", plain), trace="91 41 5")
        linked(stop, "91 41 5", visits(1, 2, 10, 11))

print(checks, "cap operation commands passed")
