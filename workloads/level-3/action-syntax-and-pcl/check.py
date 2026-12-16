"""Exercise both private readers. Supply the private directory produced by build.sh."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

home = Path(__file__).resolve().parent
build = Path(sys.argv[1]).resolve() / 'build'
seed, tool = [build / 'bin' / x for x in ('cod-seed','cod-booter')]
modes = ('--check-declarations', '--emit-c-provider', '--run')
counts = {}

def test(path, expected='', fail=None, modes=modes):
    for mode in modes:
        cmd = [seed if mode == '--parse' else tool, mode, path]
        with tempfile.TemporaryDirectory() as out:
            if mode == '--emit-c-provider':
                cmd.append(out)
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
            if fail:
                ok = 0 < r.returncode < 128 and re.search(fail, r.stderr+r.stdout)
                if mode == '--emit-c-provider':
                    assert not list(Path(out).glob('*')), cmd
            else:
                ok = r.returncode == 0 and (mode != '--run' or r.stdout.split()==expected.split())
            if not ok:
                raise SystemExit(f'{cmd} {fail} [{r.returncode}] {r.stdout} {r.stderr}')
        counts[mode] = counts.get(mode,0)+1

all_modes = ('--parse', *modes)
with tempfile.TemporaryDirectory() as root:
    root = Path(root)
    shutil.copytree(home/'reader', root, dirs_exist_ok=True)
    shutil.copytree(home/'clients', root, dirs_exist_ok=True)
    test(root/'Basic.cod','41',modes=all_modes)
    test(build/'lib/cod/monad/__modu__.cod',modes=all_modes)
    test(root/'Environment.cod','41 90 42 41 90 41')
    test(root/'Local.cod','41')
    test(root/'Ordinary.cod','41',modes=all_modes)
    test(root/'Receiver.cod',modes=all_modes)
    p = root/'Invalid.cod'
    for clause in ('from F','from (@print)'):
        p.write_text((root/'Receiver.cod').read_text().replace('UInt64 { return','UInt64 '+clause+' { return'))
        test(p,fail=r'Invalid.cod:3:',modes=all_modes)
    test(root/'Family.cod',fail='unproved')
    p = root/'Missing.cod'
    for sym in ['build','trace']:
        p.write_text(re.sub(r'effect @'+sym+r' <- \d+:UInt64;', '', (root/'Environment.cod').read_text()))
        test(p,fail='unproved')
    test(root/'shipment.cod','17 ' + '21 31 33 33 1717 21 2 '*2 + '1 1 ' + '21 171080 21 33 171089 21 2 '*2)
    p = root/'Eligible.cod'
    p.write_text((root/'shipping.cod').read_text()+'\n'+(root/'Eligibility.tail').read_text())
    test(p,'51 0 51 52 1 51 52 53 1 51 52 53 0')
    # The child file is loaded only for its unrelated exported type.
    user, decl = root/'Use.cod', root/'Declaration.cod'
    user.write_text('using "./Declaration.cod" Index;\n')
    for slot in [
        'data Slot[owner G] { action x:[-> UInt64] @ in G }',
        'proc f(action x:[-> UInt64] @ in G) -> void where [const owner G] {}',
        'proc f(action x:[-> UInt64] in G) -> action[-> UInt64] @ in G where [const owner G] { return x }',
        'proc f(action x:[-> UInt64] in G) -> void where [const owner G] { action y:[-> UInt64] @ in G = x }',
        'proc f(action x:[-> UInt64] in G) -> void where [const owner G] { action y @ = x }',
        'data Nest[owner G] { action joiner:[-> action[-> UInt64] @ in G] in G }',
        'data Accept[owner G] { action consume:[action[-> UInt64] @ in G -> bool] in G }',
    ]:
        for spelling in ('on P', 'from F', 'from (@s)', 'with Index on P', 'with Index from F',
                         'with Index from (@s)', 'on P with Index', 'from F throwing X'):
            decl.write_text('export type Index;\n'+slot.replace('@',spelling)+'\n')
            test(user,fail=r'Declaration.cod:2:\d+:',modes=all_modes)
print(counts)
