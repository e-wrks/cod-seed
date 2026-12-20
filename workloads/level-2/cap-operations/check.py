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


def check(program, error="", trace="", *, notes=(), excluded=()):
    global checks
    if 'using symbol "std:io" @print' not in program:
        program += '\nusing symbol "std:io" @print;\n'
    client.write_text(program + '\nbehave @print(77:UInt64);\n')
    dest = work / str(checks)
    dest.mkdir()
    for mode in ["--check-declarations", "--emit-c-provider", "--run"]:
        args = [tool, mode, client]
        if mode == "--emit-c-provider":
            args.append(dest)
        result = subprocess.run(args, cwd=work, text=True, capture_output=True)
        checks += 1
        case = (checks, program, result)
        if error:
            status = 2 if mode == "--run" and "knowhow signature" in error else 1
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

print(checks, "cap operation commands passed")
