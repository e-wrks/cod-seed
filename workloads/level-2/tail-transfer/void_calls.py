"""CoD v0.8.2, Establishing a callable result. Run from the build checkout."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from missing import checked, trusted
from omitted import caller, failure

header = """default UInt64
using symbol "std:io" @print
"""
ordinary = "choose(false); choose(true); behave @print(91:UInt64)"
initializer = "case flag of { true -> { 17:UInt64 }; false -> { 19:UInt64 } }"


def sample(body, form="func", calls=ordinary):
    return header + f"""{form} choose(flag:bool) {{ {body} }}
proc demo() -> void {{ {calls} }}
demo();
"""


def producers():
    yield "ProcCaseResult", sample("val n <- " + initializer + "; return", "proc"), "91"
    for tag, expr in [("Case", "case flag of { _ -> { break } }"), ("Try", "try { {} } finally { {} }")]:
        yield "Return" + tag, sample("return " + expr), "91"
        yield "Child" + tag, sample("return {{ " + expr + " }}"), "91"
        scalar = initializer if tag == "Case" else "try { 17:UInt64 } finally { {} }"
        yield "Val" + tag, sample("val n <- " + scalar + "; return"), "91"
        yield "Discard" + tag, sample(scalar + ":void"), "91"
    yield "Cleanup", caller("func", "defer { {} }; return"), "17 19 91"
    for form in ("proc", "func"):
        early = initializer.replace("17:UInt64", "return")
        guard = "try { 19:UInt64 } finally { if (flag) { return } }"
        for tag, expr in [("Case", early), ("Try", guard)]:
            yield form + tag + "Exit", caller(form, "val n <- " + expr + "; " + failure), "71 19 91"
        yield form + "Child", caller(form, "return {{ case flag of { _ -> { return } } }}"), "17 19 91"


def uses():
    for tag, expr in [
        ("Tail", "choose(false)"), ("Discard", "choose(false):void"),
        ("Return", "return choose(false)"), ("If", "if (true) { choose(false) } else { {} }"),
        ("Case", "case true of { _ -> { choose(false) } }"),
        ("Try", "try { choose(false) } finally { {} }"),
        ("Finally", "try { {} } finally { choose(false) }"),
        ("Defer", "defer choose(false)"), ("Block", "defer { choose(false) }"),
    ]:
        answer = "" if tag in ("Tail", "Return") else "91"
        if answer:
            expr += "; behave @print(91:UInt64)"
        yield "Use" + tag, sample("{}", calls=expr), answer
    yield "AnchorTail", sample("if (flag) { {} } else { choose(true) }"), "91"
    yield "AnchorReturn", sample("if (flag) { return } else { return choose(true) }"), "91"
    for tag, use in [("Discard", "(pair(mark(17), mark(19))):void"), ("Tail", "pair(mark(17), mark(19))"),
                     ("Defer", "defer pair(mark(17), mark(19))")]:
        yield "Inputs" + tag, header + """proc mark(n:UInt64) -> UInt64 { behave @print(n); return n }
proc pair(a:UInt64, b:UInt64) { behave @print(a + b) }
proc demo() -> void { """ + use + """ }
demo();
""", "17 19 36"


def relays():
    for tag, proof in [("Ready", "{}"), ("Case", "case true of { _ -> { break } }"),
                       ("Try", "try { {} } finally { {} }")]:
        leaf = "func leaf() { " + proof + " }"
        for position in ("Before", "After"):
            def program(first, second, call="relay()"):
                definitions = [first, second] if position == "Before" else [second, first]
                return header + "\n".join(definitions) + f"""
proc demo() -> void {{ {call}; behave @print(91:UInt64) }}
demo();
"""
            for use, body in [("Prefix", "leaf(); return"), ("Return", "return leaf()"),
                              ("Tail", "leaf()"), ("Repeated", "leaf(); leaf(); return")]:
                yield tag + use + position, program(leaf, "func relay() { " + body + " }"), "91"
            anchor = "func anchor(flag:bool) { if (flag) { " + proof + " } else { return relay() } }"
            yield tag + "Anchor" + position, program(anchor, "func relay() { return anchor(true) }",
                                                     "anchor(false)"), "91"


def controls():
    yield from producers()
    yield from uses()
    yield from relays()


def refusals():
    for form in ("func", "proc"):
        for tag, expr in [("Child", "{{ case flag of { _ -> { return } } }}"), ("Val", "val n <- " + initializer)]:
            yield form + tag + "Miss", caller(form, expr + "; " + failure), 4, 4
    # No calls at entry. The producer itself must have independent evidence.
    for name, body in [("Recursive", "return leaf()"), ("RecursivePrefix", "leaf(); return"),
                       ("RecursiveTail", "leaf()"), ("RecursiveDiscard", "leaf():void; return"),
                       ("DeadAnchor", "if (true) { leaf() } else { {} }")]:
        yield name, header + "func leaf() { " + body + " }\nbehave @print(91:UInt64);\n", 3, 4
    for name, first, second in [("Cycle", "a", "b"), ("ReversedCycle", "b", "a")]:
        yield name, header + f"""func {first}() {{ return {second}() }}
func {second}() {{ return {first}() }}
behave @print(91:UInt64);
""", 3, 4
    yield "ScalarDiscard", header + """func leaf() { 42:UInt64 }
proc demo() -> void { leaf():void; behave @print(91:UInt64) }
demo();
""", 3, 17


def verify(driver):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / ".cod/packages").mkdir(parents=True)
        source = root / "__main__.cod"
        seed = driver.name == "cod-seed"
        for name, text, answer in controls():
            source.write_text(text)
            (trusted if seed else checked)(driver, source, root, name, answer)
        if not seed:
            for name, text, line, code in refusals():
                source.write_text(text)
                checked(driver, source, root, name, line=line,
                        diagnostic=(6, f"error: operand checking failed (code {code})"))


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
