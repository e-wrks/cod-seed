"""Distinguish two checked departures at construction and one shared exit at invocation."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
tool = Path(sys.argv[1]).resolve()


def verify(path, answer, diagnostic="16:23:"):
    for mode in ('--check-declarations', '--emit-c-provider', '--run'):
        with tempfile.TemporaryDirectory() as folder:
            cmd = [tool, mode, path]
            if mode == '--emit-c-provider':
                cmd.append(folder)
            result = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            if answer is None:
                assert 0 < result.returncode < 128 and diagnostic in result.stderr, result
                assert not list(Path(folder).iterdir())
            else:
                assert result.returncode == 0, result
                if mode == '--run':
                    assert result.stdout.split() == answer.split(), result


separate = here / 'limits/TwoErrors.cod'
verify(separate, None, "16:23: error: generic")
with tempfile.TemporaryDirectory() as folder:
    same = Path(folder) / 'Same.cod'
    same.write_text(separate.read_text().replace('data Build <: Exception { n:UInt64 }\n', '')
                    .replace('Build', 'Syntax'))
    verify(same, '41')
verify(here / 'invocation/Handled.cod', '90 117 90 91 143 90 17 90 91 43')
verify(here / "limits/InlineCatch.cod", None, "45:26: error: completion")
print('Checked departures, four callers in all three modes')
