"""Compare the regular compiler's source scanner and Rune predicates."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


here = Path(__file__).resolve().parent
repo = here.parents[2]
build = Path(sys.argv[1]).resolve()
driver = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else build / "bin/cod-booter"
seed = build / "bin/cod-seed"
profile_hash = "6548dc67802921ec6b68305cc32159abc5351cb94f829a064adc925fab6acb39"
scan = b"""1 0 11 2 12 19 1 20 26 6 26 28 1 28 34 1 35 38 6 38 42 1 42 45
1 46 49 1 50 55 1 56 59 1 60 63 7 63 66 17 67 70 19 70 73 18 73 76 16 76 79 6 80 82 13 83 85"""


def observed(cmd, message=None):
    r = subprocess.run(cmd, capture_output=True)
    if message:
        assert 0 < r.returncode < 126 and not r.stdout and message in r.stderr, (cmd, r.stderr[:500])
    else:
        assert r.returncode == 0 and not r.stderr, (cmd, r.stderr[:500])
    return r.stdout


with tempfile.TemporaryDirectory() as tmp:
    stage = Path(tmp)
    (stage / "booter").symlink_to(repo / "booter")
    client = stage / "workloads/level-2/profile/__main__.cod"
    client.parent.mkdir(parents=True)
    for name, output in (("Names", b"41"), ("Scan", scan), ("Profile", None), ("Lexemes", b"47 6")):
        client.write_bytes((here / (name + ".cod")).read_bytes())
        providers = stage / name
        providers.mkdir()
        observed([driver, "--check-declarations", client])
        observed([driver, "--emit-c-provider", client, providers])
        assert all((providers / f"cod_providers.{ext}").stat().st_size for ext in ("c", "h"))
        trace = observed([driver, "--run", client])
        if output is None:
            assert sha256(trace).hexdigest() == profile_hash
        else:
            assert trace.split() == output.split(), (name, trace)
        if name != "Lexemes":
            ir = stage / "main.ll"
            observed([seed, "--translate", client, "--emit-llvm", ir])
            exe = stage / "linked"
            observed([build / "bin/clang", "-O1", ir, build / "lib/libcod-runtime.a", "-o", exe])
            assert observed([exe]) == trace
    empty = stage / "empty"
    empty.mkdir()
    for bad in ("₂".encode(), "\u200d".encode(), "\ufe0f".encode(), b"\xff", b"\xe2\x82"):
        prefix = "proc f() -> void { val 名".encode()
        client.write_bytes(prefix + bad + b" <- 41:UInt64 }\nproc later() -> UInt64 { return false }\n")
        site = f":1:{len(prefix) + 1}:".encode()
        observed([seed, "--parse", client], site)
        for mode in ("--check-declarations", "--emit-c-provider", "--run"):
            observed([driver, mode, client] + ([empty] if mode == "--emit-c-provider" else []), site)
            assert not list(empty.iterdir())
    client.write_text((here / "Lexemes.cod").read_text().replace(
        'lexeme(symbol, "operator")', 'lexeme(space, "operator")', 1))
    for mode in ("--check-declarations", "--emit-c-provider", "--run"):
        observed([driver, mode, client] + ([empty] if mode == "--emit-c-provider" else []),
                 b"operand checking failed (code 2)")
        assert not list(empty.iterdir())
    print("Unicode 18.0.0 classes, byte spans, fresh keyword boundaries and source diagnostics matched")
