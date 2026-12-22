"""Parcel policy callers under CoD v0.7.3."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
POLICY = (HERE / "Policy.cod").read_text()


def programs(cap):
    source = POLICY
    prefix = "Type"
    if cap:
        prefix = "Cap"
        source = source.replace("type ", "cap ").replace("knowhow Score[P]", "knowhow Score[cap P]").replace(
            "forall [P,", "forall [cap P,")
    first = source.index("knowhow")
    block = source.index("knowhow Score[Weight]")
    second = source.index("knowhow Score[Volume]")
    helper = source.index("func rank")
    calls = source.index("behave")
    short = source[:first] + source[helper:].replace(", Score[P]", "").replace("Score::score(mass, volume)", "mass")
    emit = source[calls:]
    for tag, text, expect in [
        ("Slots", short, "12 12"),
        ("Labels", short.replace("where [Weight]", "where [Weight -> P]"), "12 12"),
        ("Dummy", short.replace(emit, "proc dummy() -> void { val count <- 1:UInt64 }\n"+emit), "12 12"),
        ("Missing", short.replace(" where [Weight]", ""), None),
        ("Label", short.replace("where [Weight]", "where [Weight -> Q]"), None),
        ("Wrong", short.replace("where [Weight]", "where [UInt64]" if cap else "where [Other]").replace(
            "type Weight;", "type Weight; cap Other;"), None),
    ]:
        yield prefix+tag, text, {}, expect
    if not cap:
        builtin = short.replace("where [Weight]", "where [UInt64]").replace("where [Volume]", "where [UInt64]")
        inferred = builtin.replace("mass:UInt64", "mass:P")
        yield "Builtin", builtin, {}, "12 12"
        yield "Inferred", inferred, {}, "12 12"
        yield "Conflict", inferred.replace("[UInt64]", "[bool]",1), {}, None
    head = "export "+source[first:block].replace("    func", "    export func")
    fixed = source[helper:calls].replace("rank(", "byWeight(").replace(
        "forall [cap P, Score[P]]" if cap else "forall [P, Score[P]]", "forall [Score[Weight]]")
    fixed = fixed + fixed.replace("Weight", "Volume") + emit.replace(
        "rank(", "byWeight(", 1).replace("rank(", "byVolume(").replace(" where [Weight]", "").replace(" where [Volume]", "")
    for name, start, files in [
        ("Local", source[:block], {}),
        ("Imported", 'import "./Score.cod" Score;\n'+source[:first], {"Score.cod":head})
    ]:
        impl = source[block:helper]
        for label,code,expect in [
            ("",impl+source[helper:],"12 3"),
            ("Reverse",source[second:helper]+source[block:second]+source[helper:],"12 3"),
            ("Fixed",impl+fixed,"12 3"),
            ("Impl",source[block:second],""),
            ("Idle",source[helper:calls].replace("Score::score(mass, volume)", "mass"),""),
            ("NoImpl",source[block:second]+source[helper:],None),
            ("Omit",impl+source[helper:].replace(" where [Weight]",""),None),
            ("Unbounded",impl+source[helper:].replace(", Score[P]","").replace("Score::","P::"),None)
        ]:
            yield prefix+name+label,start+code,files,expect
        body = source[helper:calls]
        wrong = body.replace("cap P", "P") if cap else body.replace("[P,", "[cap P,")
        yield prefix+name+"IdleMismatch", start+wrong.replace("Score::score(mass, volume)", "mass"), files, None
        yield prefix+name+"NoProof", start+impl+body.replace(", Score[P]", "")+emit, files, None
        yield prefix+name+"Duplicate", start+impl.replace("Score[Volume]", "Score[Weight]")+body+emit, files, None
        yield prefix+name+"MissingOperation", start+impl+body.replace("Score::score", "Score::other")+emit, files, None
        switched = impl.replace("return mass", "return spare").replace(
            "return volume", "return mass").replace("return spare", "return volume")
        yield prefix+name+"Bodies", start+switched+body+emit, files, "3 12"
        unused = fixed.replace("Score::score(mass, volume)", "mass")
        yield prefix+name+"Unused", start+impl+source[helper:].replace("Score::score(mass, volume)", "mass"), files, "12 12"
        yield prefix+name+"MissingUnused", start+source[second:helper]+source[helper:].replace(
            "Score::score(mass, volume)", "mass"), files, None
        yield prefix+name+"FixedUnused", start+impl+unused, files, "12 12"
        yield prefix+name+"MissingFixed", start+source[second:helper]+unused, files, None
        yield prefix+name+"ExtraSlot", start+impl+fixed.replace("3:UInt64)", "3:UInt64) where [Weight]", 1), files, None
        yield prefix+name+"Mismatch", start+impl.replace("mass:UInt64", "mass:UInt32", 1), files, None
        yield prefix+name+"Swapped", start+impl+source[helper:calls]+emit.replace("Weight", "W").replace(
            "Volume", "Weight").replace("[W]", "[Volume]"), files, "3 12"
        if files:
            rank = 'using "./Score.cod" Score { score }\nexport '+source[helper:calls].replace("Score::", "")
            imports = {**files, "Rank.cod": rank}
            use = 'using "./Rank.cod" rank;\n'
            yield prefix+"Alias", (start+impl+source[helper:]).replace("Score", "Scale").replace(
                '"./Scale.cod" Scale;', '"./Score.cod" Score as Scale;'), files, "12 3"
            yield prefix+"RankLabel", use+start+impl+emit.replace("[Weight]", "[Weight -> P]"), imports, "12 3"
            yield prefix+"Rank", use+start+impl+emit, imports, "12 3"
            yield prefix+"RankLate", start+impl+use+emit, imports, "12 3"
            yield prefix+"RankMissing", use+start+source[block:second]+emit, imports, None
    dummy = "proc dummy() -> void { val count <- 1:UInt64 }\n"
    for tag, bad in [("Missing", ""), ("Mislabel", " where [Weight -> Q]"),
                     ("Wrong", " where [UInt64]" if cap else " where [Other]")]:
        calls = emit.replace(" where [Weight]", bad)
        code = short.replace(emit, dummy+calls)
        if "Other" in bad:
            code = code.replace("type Weight;", "type Weight; cap Other;")
        yield prefix+tag+"WithLocal", code, {}, None
    yield prefix+"Inside", short.replace(emit, "proc demo() -> void {\n"+emit+"}\ndemo();\n"), {}, "12 12"


def verify(driver, name, source, files, expected):
    with TemporaryDirectory(prefix="parcel-") as work:
        project = Path(work)
        (project / ".cod/packages").mkdir(parents=True)
        for path, contents in files.items():
            (project / path).write_text(contents)
        (project / "__main__.cod").write_text(source)
        for mode, output in [("--check-declarations", None), ("--emit-c-provider", "provider"),
                             ("--emit-bc", "client.bc"), ("--emit-llvm", "client.ll"), ("--run", None)]:
            command = [driver, mode, "__main__.cod"]
            if output:
                command.append(output)
            if output == "provider":
                (project / output).mkdir()
            result = run(command, cwd=project, text=True, capture_output=True)
            context = name, mode, result, source, files
            if expected is None:
                assert result.returncode in (1, 2) and ": error:" in result.stderr, context
                assert not result.stdout, context
            else:
                assert result.returncode == 0, context
                if mode == "--run":
                    assert " ".join(result.stdout.split()) == expected, context
            if output == "provider":
                products = {f.name for f in (project / output).iterdir()}
                assert products == (set() if expected is None else {"cod_providers.c", "cod_providers.h"}), context
            elif output:
                assert (project / output).exists() == (expected is not None), context
        print(name, expected if expected is not None else "rejected")


if __name__ == "__main__":
    driver = Path(sys.argv[1]).resolve()
    count = 0
    for cap in (False, True):
        for example in programs(cap):
            verify(driver, *example)
            count += 1
    print(count, "cases,", 5*count, "commands")
