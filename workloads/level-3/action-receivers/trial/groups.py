"""Edit the ordinary grouping caller, keeping each written application intact."""
from pathlib import Path


def groups():
    base = (Path(__file__).resolve().parents[1] / "Grouping.cod").read_text()
    start = base.index("proc choose(")
    end = base.index("region Rules")
    factory = base[start:end]

    def constrained(left, right):
        return (factory.replace("a:[-> bool]", "a:[-> bool] on " + left)
                .replace("b:[-> bool]", "b:[-> bool] on " + right)
                .replace("-> action[-> bool]", "-> action[-> bool] on Choice"))

    families = [constrained("Step", "Step"), constrained("Choice", "Step"),
                constrained("Step", "Choice")]
    source = base[:start] + "".join(families) + base[end:]
    source = source.replace("width:UInt64)", "width:UInt64, test:UInt64)").replace(
        "    parser():void;", """    val value <- parser();
    if (test == 4) {
        assert !value && outer.visits == 2:UInt64;
        assert run.session.outcome == (EmptySuccess:ParseOutcome);
        assert run.session.state.offset == 0:UInt64;
        case run.session.continuation of {
            null -> { return 99:UInt64 };
            ref hint:const ExpectedItem in run -> { assert hint.bytes[0:UInt64] == 109:UInt8 }
        };
        return 4:UInt64
    };
    if (test == 5) {
        assert !value && outer.visits == 1:UInt64;
        assert run.session.outcome == (ConsumedSuccess:ParseOutcome);
        assert run.session.state.offset == 2:UInt64;
        return 5:UInt64
    };
    if (test == 6) {
        assert outer.visits == 3:UInt64 && run.session.state.offset == 0:UInt64;
        assert run.session.outcome == (EmptyFailure:ParseOutcome);
        assert only_token(run.issue, 109:UInt8);
        return 6:UInt64
    };
    if (test == 7) {
        assert outer.visits == 1:UInt64 && run.session.state.offset == 1:UInt64;
        assert run.session.outcome == (ConsumedFailure:ParseOutcome);
        assert only_token(run.issue, 114:UInt8);
        return 7:UInt64
    };""")
    source = source.replace("c:UInt64)", "c:UInt64, test:UInt64)")
    for width in ["32", "64"]:
        source = source.replace(f"observe(parser, {width}:UInt64)", f"observe(parser, {width}:UInt64, test)")
    source = source.replace("trial(1,2,3));", """trial(1,2,3,1));
assert trial(2,4,3,4) == 4;
assert trial(5,2,3,5) == 5;
assert trial(2,2,2,6) == 6;
assert trial(3,5,5,7) == 7;""")
    start = source.index("    action pair =")
    end = source.index("    val first_result")
    for name, inner, outer, output in [
        ("Left", "first, second", "pair, last", "1 1 1 1 114"),
        ("Right", "second, last", "first, pair", "1 2 1 2 33"),
    ]:
        for suffix, annotation in [("Named", ""), ("Typed", ":[-> bool] from (@input_rule) in rules"),
                                   ("Inline", None)]:
            declaration = f"    action pair{annotation} = choose({inner});\n"
            args = outer
            if annotation is None:
                declaration = ""
                args = outer.replace("pair", f"choose({inner})")
            program = source[:start] + declaration + f"    action parser = choose({args});\n" + source[end:]
            yield name + suffix, program, output
            if name + suffix == "RightTyped":
                both = program[:program.index("assert trial(2,4,3")].replace(
                    "    action parser = choose(first, pair);", """    action lhs = choose(first, second);
    action parser = choose(lhs, pair);""").replace("assert outer.visits == 3:", "assert outer.visits == 4:")
                yield "MissingBoth", both, "error:"
                yield "Both", both.replace("region Rules", constrained("Choice", "Choice") + "region Rules"), "1 1 1 1 114"
            if name + suffix == "LeftNamed":
                yield from mapped(program, families[0])
    yield "MissingOuter", source.replace(families[-1], ""), "error:"


def mapped(program, factory):
    # A separately configured leaf maps only a successful result. Each 77
    # must come from the successful first leaf of trial(5,2,3,5).
    wrapper = """data Mapped[owner G] { action source:[-> bool] from (@input_rule) in G }
func invert(answer:bool) -> bool { return !answer }
proc map_answer(item:const Mapped in G) -> bool where [const owner G] {
    val value <- item.source();
    if (@input_rule.run.outcome == (EmptyFailure:ParseOutcome) ||
        @input_rule.run.outcome == (ConsumedFailure:ParseOutcome)) return false;
    behave @print(77:UInt64);
    return invert(value)
}
proc (const Mapped in G).(())() -> bool from (@input_rule) where [const owner G] {
    return map_answer(self)
}
"""
    source = program.replace(factory, wrapper + factory.replace("a:[-> bool] on Step", "a:[-> bool] on Mapped"))
    source = source.replace("action pair = choose(first, second);", """const ref stored = make Mapped in rules { source = first };
    action mapped:[-> bool] from (@input_rule) in rules = stored;
    action pair = choose(mapped, second);""")
    source = source.replace("@input_rule.result <- false", "@input_rule.result <- code == 5:UInt64")
    logged = source.replace("from (@input_rule)", "from (@input_rule, @print)")
    yield "Mapped", logged, "1 1 1 1 114 77 77"
    yield "Quiet", source.replace("behave @print(77:UInt64);", "assert value;"), "1 1 1 1 114"
    yield "MixedCeilings", logged.replace("const proc Step.(())() -> bool from (@input_rule, @print)",
                                           "const proc Step.(())() -> bool from (@input_rule)").replace(
        "action first:[-> bool] from (@input_rule, @print)", "action first:[-> bool] from (@input_rule)"), "error: operand checking failed (code 186)"
