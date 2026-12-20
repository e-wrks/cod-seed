"""Exercise the supported direct-tag profile in a fresh project at both widths."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
reader = Path(sys.argv[1]).resolve()
legacy = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
desk = (here / "__main__.cod").read_text()
answer = [11, 3, 12, 13, 14, 4, 41]
unavailable = [92]


def run(compiler, source, expected, branch="main"):
    (project / "__main__.cod").write_text(source)
    result = subprocess.run([compiler, "--project-git-url", "https://github.com/e-wrks/cod-seed",
                             "--project-stable-branch", branch, "--run", "__main__.cod"],
                            cwd=project, text=True, capture_output=True)
    assert result.returncode == 0 and not result.stderr and result.stdout.split() == list(map(str, expected * 2)), result


def reopen(program):
    assert program.count(", true));") == 2
    return program.replace(", true));", ", false));")


with tempfile.TemporaryDirectory() as scratch:
    project = Path(scratch)
    (project / ".cod/packages").mkdir(parents=True)
    values = project / "Values.cod"
    values.write_bytes((here / values.name).read_bytes())
    run(reader, desk, answer)
    saved = reopen(desk)
    run(reader, saved, answer)
    run(reader, saved.replace("Issued, Amended", "Issued as Earlier, Amended")
                     .replace("make Issued", "make Earlier"), answer)
    run(reader, saved.replace("make Issued[ReportId]", "make Amended[ReportId]"), unavailable)
    run(reader, saved, unavailable, "different")
    print("Compatible and unavailable selections checked at both widths")

    decision = (here / "Decision.cod").read_text()
    fees = project / "Fees.cod"
    now = (here / fees.name).read_text()
    fees.write_text(now)
    live = decision[:decision.index("proc test")] + """proc live() -> void {
    own region grammar:Desk <- make region g:Desk {
        action testValue:[UInt64 -> bool] in g = accepted
        ticket = make Ticket in g { testValue = testValue }
    }
    assert grammar.ticket.testValue(41:UInt64)
}
live();
"""
    run(reader, live, [])
    if legacy:
        # The old spelling is input to the separate, earlier writer alone.
        fees.write_text(now.replace("export functor", "export own proc"))
        run(legacy, decision.replace("∀[", "where ["), [41])
        fees.write_text(now)
        run(reader, reopen(decision), unavailable)
        print("The same name and signature did not admit the former forwarding receiver")
