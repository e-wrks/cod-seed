"""Exercise independent void evidence under CoD v0.8.2, Establishing a callable result."""
from pathlib import Path
from missing import checked, trusted
from tempfile import TemporaryDirectory
import sys

failure = "throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)"
both = "71 73 91"
normal = "17 19 91"
sometimes = "17 73 91"


def caller(form, body, written=False):
    imports = 'using "std:exceptions" IndexOutOfBoundsError;'
    if "MissingReturnError" in body:
        imports += '\nusing "std:exceptions" MissingReturnError;'
    result = " -> void" if written else ""
    return f"""default UInt64
using symbol "std:io" @print
{imports}
{form} choose(flag:bool){result} {{ {body} }}
proc demo() -> void {{
    try {{ choose(false); behave @print(17:UInt64) }} catch (e:const IndexOutOfBoundsError) {{ behave @print(71:UInt64) }};
    try {{ choose(true); behave @print(19:UInt64) }} catch (e:const IndexOutOfBoundsError) {{ behave @print(73:UInt64) }};
    behave @print(91:UInt64)
}}
demo();
"""


def missing():
    loop = "while (true) { " + failure + " }"
    for tag, body in [
        ("WhileExit", loop), ("AfterWhile", loop + "; return"),
        ("LoopCase", "while (true) { case flag of { _ -> { " + failure + " } } }"),
        ("LoopTry", "while (true) { try { return } finally { " + failure + " } }"),
        ("Mixed", "if (flag) { " + failure + " } else { " + loop + " }"),
    ]:
        yield tag, "func", body
    for tag, body in [
        ("Throw", failure), ("ThrowFinal", "try { " + failure + " } finally { {} }"),
        ("ThrowOnly", "case flag of { _ -> { " + failure + " } }"),
        ("WrongCatch", "try { " + failure + " } catch (other:const MissingReturnError) { {} }"),
        ("Replaced", "try { return } finally { " + failure + " }"),
    ]:
        yield tag, "proc", body


def supported():
    for form in ("func", "proc"):
        for tag, body, trace in [
            ("Variable", "while (flag) { " + failure + " }", sometimes),
            ("Break", "while (true) { break }", normal),
            ("BreakOrThrow", "while (true) { if (flag) { " + failure + " }; break }", sometimes),
            ("LoopReturn", "while (true) { return }", normal),
            ("ReplaceThrow", "try { " + failure + " } finally { return }", normal),
            ("Early", "if (flag) { " + failure + " }", sometimes),
            ("Normal", "{}", normal),
        ]:
            yield form + tag, caller(form, body), trace
    yield "ProcBitsTail", caller("proc", "41:UInt64"), normal


def rejected():
    yield from missing()
    for form in ("func", "proc"):
        for tag, body in [
            ("FalseReturn", "while (false) { return }; " + failure),
            ("DeadBreak", "while (true) { if (false) { break }; " + failure + " }"),
            ("CancelledContinue", "while (true) { try { continue } finally { " + failure + " } }"),
            ("Cancelled", "while (true) { try { break } finally { " + failure + " } }"),
            ("NoResume", "try { return } finally { while (true) { " + failure + " } }"),
            ("NoResult", "try { " + failure + " } finally { while (true) { break } }"),
            ("Child", "{{ return }}; " + failure),
        ]:
            yield form + tag, form, body
    for tag, arms in [
        ("DeadScan", "_ -> { " + failure + "; { fallthrough } }; _ -> { break }"),
        ("DeadExit", "_ -> { " + failure + "; break }"),
        ("ShadowedExit", "_ | false -> { break }; _ -> { " + failure + " }"),
    ]:
        yield tag, "proc", cleanup_case(arms)
    yield "OutputFailure", "proc", "behave @print(42:UInt64); " + failure
    yield "ExternalCatch", "proc", ("try { try { return } finally { " + failure +
                                    " } } catch (e:const IndexOutOfBoundsError) { " + failure + " }")
    for tag, inner in (("Loop", "while (true) { break }"), ("Case", "case flag of { _ -> { break } }")):
        yield "Inner" + tag, "proc", "try { return } finally { while (true) { " + inner + "; " + failure + " } }"


def cleanup_case(arms):
    return "try { return } finally { while (true) { case flag of { " + arms + " }; break } }"


def controls(seed=False):
    for name, text, answer in positive():
        # Keep written twins for the trusted seed's existing limits.
        helper = name in ("EmptyBefore", "EmptyAfter", "PrintBefore", "PrintAfter")
        limited = helper or name in ("ProcBitsTail", "UseDiscard", "UseReturn", "UseTail")
        if not seed or not limited:
            yield name, text, answer
        if limited:
            signature = "proc leaf()" if helper else "proc choose(flag:bool)"
            yield name + "Written", text.replace(signature + " {", signature + " -> void {"), answer


def positive():
    for tag, form, body in missing():
        yield tag + "Written", caller(form, body, True), both
    yield from supported()
    for form in ("proc", "func"):
        for tag, body, trace in [
            ("Preserved", "try { return } finally { while (true) { break } }", normal),
            ("ReplacedThrow", "try { " + failure + " } finally { while (true) { return } }", normal),
            ("Conditional", "try { return } finally { if (flag) { " + failure + " } }", sometimes),
            ("Caught", "try { " + failure + " } catch (e:const IndexOutOfBoundsError) { {} }", normal),
            ("FalseSuffix", "while (false) { " + failure + " }; return", normal),
            ("ContinueReturn", "while (true) { try { continue } finally { return } }", normal),
            ("ContinueBreak", "while (true) { try { continue } finally { break } }", normal),
            ("BreakFinally", "while (true) { try { break } finally { {} } }", normal),
        ]:
            yield form + tag, caller(form, body), trace
    yield "LocalCase", caller("proc", cleanup_case("_ -> { break }")), normal
    yield "LiveScan", caller("proc", cleanup_case("_ -> { fallthrough }; _ -> { break }")), normal
    inside = "try { " + failure + " } catch (e:const IndexOutOfBoundsError) { {} }"
    yield "InternalCatch", caller("proc", "try { return } finally { " + inside + " }"), normal
    output = "behave @print(42:UInt64)"
    printed = "42 17 42 19 91"
    for tag, body in [
        ("Output", output), ("OutputPrefix", output + "; return"),
        ("OutputCleanup", "try { return } finally { " + output + " }"),
        ("OutputReplace", "try { " + failure + " } finally { " + output + "; return }"),
    ]:
        yield tag, caller("proc", body), printed
    for tag, body, trace in [("Empty", "", normal), ("Print", output, printed)]:
        leaf = "proc leaf() { " + body + " }\n"
        text = caller("proc", "leaf(); return")
        yield tag + "Before", text.replace("proc choose", leaf + "proc choose"), trace
        yield tag + "After", text.replace("proc demo", leaf + "proc demo"), trace
    for tag, expr in [
        ("Discard", "choose(flag):void"), ("Return", "return choose(flag)"),
        ("Tail", "choose(flag)"), ("Prefix", "choose(flag); return"), ("Defer", "defer choose(flag)"),
    ]:
        wrapper = "proc use(flag:bool) -> void { " + expr + " }\nproc demo()"
        text = caller("proc", "{}").replace("proc demo()", wrapper)
        yield "Use" + tag, text.replace("choose(false)", "use(false)").replace("choose(true)", "use(true)"), normal
    yield "Standalone", caller("proc", "{{ " + failure + " }}", True), both


def refusals():
    for tag, form, body in rejected():
        yield tag, caller(form, body)
    for form in ("func", "proc"):
        for tag, body in [("Unused", failure), ("BackEdge", "while (true) {}"),
                          ("Continue", "while (true) { continue }"), ("Recursive", "choose(flag); return")]:
            # Do not enter the intentionally nonterminating bodies.
            yield form + tag, caller(form, body).split("proc demo()")[0] + "behave @print(91:UInt64);\n"


def verify(driver):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / ".cod/packages").mkdir(parents=True)
        source = root / "__main__.cod"
        seed = driver.name == "cod-seed"
        for name, text, answer in controls(seed):
            source.write_text(text)
            (trusted if seed else checked)(driver, source, root, name, answer)
        if not seed:
            for name, text in refusals():
                source.write_text(text)
                line = next(i for i, row in enumerate(text.splitlines(), 1) if " choose(flag:bool)" in row)
                checked(driver, source, root, name, line=line,
                        diagnostic=(6, "error: operand checking failed (code 4)"))


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
