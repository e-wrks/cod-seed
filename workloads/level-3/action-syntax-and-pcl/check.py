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
                         'with Index from (@s)', 'on P with Index', 'from F throwing X', 'with (@s)'):
            decl.write_text('export type Index;\n'+slot.replace('@',spelling)+'\n')
            test(user,fail=r'Declaration.cod:2:\d+:',modes=all_modes)
    # A trailing owner does not reopen the old suffix on an action result.
    for clause in ('from F','from (@s)'):
        decl.write_text('export type Index;\nproc f(action x:[-> UInt64] in G) -> action[-> UInt64] in G '
                        +clause+' where [const owner G] { return x }\n')
        test(user,fail=r'Declaration.cod:2:61:',modes=all_modes)
    dep = (root/'Departure.cod').read_text()
    p.write_text(dep.replace('effect @trace <- 24:UInt64;', ''))
    test(p,fail='unproved')
    print('Signatures, timing, shipment and inactive code',counts,flush=True)
    counts.clear()

    # Replace only the generic driver. Its own call to observe needs @trace.
    alt = root/'Alternative.cod'
    policy = root/'Policy.cod'
    body = (home/'pcl/Alternative.cod').read_text().replace('./Boundary.cod','./Dispatch.cod')
    source = policy.read_text()
    prefix = 'using symbol "./Need.cod" @trace as @alias;\nusing symbol "./Need.cod" @extra;\n'
    def require(clause, imports=prefix):
        alt.write_text(imports+body.replace('Alternative[Parsing] {','Alternative[Parsing]'+clause+' {'))
    for clause in ('',' with (@alias)'):
        require(clause)
        test(alt,modes=('--parse',))
        test(policy,'17')
        p.write_text(source.replace('41:UInt64','0:UInt64'))
        test(p,'43')
        p.write_text(source.replace('effect @trace <- 41:UInt64;', ''))
        test(p,fail='unproved')
        p.write_text(p.read_text().replace('(mark <- chosen()):void;', ''))
        test(p,'99')
    require(' with (@extra)')
    test(policy,fail='code 2\\)')
    (root/'Other.cod').write_text('export val symbol @trace:UInt64;\n')
    require(' with (@alias)',prefix.replace('Need','Other',1))
    test(policy,fail='code 2\\)')
    require(' with (@alias, @extra)')
    test(policy,fail='unproved')
    p.write_text(source.replace('val mark','effect @extra <- 1:UInt64; val mark'))
    test(p,'17')
    print('Transitive implementation needs',counts,flush=True)
    counts.clear()

for name, expected in [('pcl/Example','17'), ('pcl/Shared','41'), ('cases/Values','41 17 0'),
                       ('cases/Run','114 33 114 0 7 0 71 41 7'), ('cases/Move','17 17'),
                       ('reader/Departure','17 90 41 31 41 '*2)]:
    test(home/(name+'.cod'),expected)
test(home/'limits/Wide.cod',fail=r'Wide.cod:7:27:')
test(home/'limits/factory/Rewrite.cod',fail=r'Stock.cod:6:40:')
print('Delivery, movement, reentry and located limits',counts,flush=True)
counts.clear()
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    run, leaves = path/'Run.cod',path/'Leaves.cod'
    for p in (run,leaves):
        shutil.copy(home/'cases'/p.name,p)
    def no_context(s):
        return s.replace('during(() => {{','{{').replace('}}, run.session, run.issue)','}}')
    def split():
        for p in (run,leaves):
            shutil.copy(home/'cases'/p.name,p)
        subprocess.run(['patch','-s','--fuzz=0','-p1','-d',path,'-i',home/'cases/split.diff'],check=True)
    leaves.write_text(no_context(leaves.read_text()))
    test(run,fail='unproved')
    split()
    write = r'Run.cod:11:9:.*unproved'
    test(run,fail=write)
    leaves.write_text(no_context(leaves.read_text()))
    test(run,fail=write)
    split()
    # New demands cannot be discharged by installing a context just at the write.
    s = run.read_text()
    run.write_text('using "pcl/Boundary.cod" during;\nusing "pcl" { ParseRun, fresh_run };\n'
        + s.replace('    own region g:', '    own region ctx:ParseRun <- fresh_run(64:UInt64);\n    own region g:')
           .replace('        compose(first, second, last, mode);',
                    '        during(() => {{ compose(first, second, last, mode) }},ctx.session,ctx.issue);'))
    test(run,fail=r'Run.cod:13:9:.*unproved')
    run.write_text(s[:s.index('    if (mode')]+'    action replacement = second.read;\n'
                   '    first.read = replacement\n}\n'+s[s.index('region Grammar'):s.index('trial(1,')]
                   +'trial(6,9,6,9);\n')
    test(run,'0')
    leaves.write_text(leaves.read_text().replace('effect @input_rule = outer;', ''))
    test(run,fail='unproved')
    print('Local and imported field contracts',counts)
    counts.clear()
    test(home/'limits/Head.cod',fail=r'Head.cod:2:25:',modes=all_modes)
    test(home/'limits/Return.cod',fail=r'Return.cod:8:5:')
    test(home.parents[1]/'level-2/knowhow/relations/Vendor.cod',modes=all_modes)
    p = path/'Test.cod'
    p.write_text((home/'reader/Ordinary.cod').read_text().replace('using symbol','symbol from'))
    test(p,'41',modes=all_modes)
    shutil.copy(home/'reader/Identity.cod',path)
    move = (home/'cases/Move.cod').read_text().replace('./../reader/', './')
    p.write_text(move.replace('    action second:', '    own region h:Grammar <- make region {};\n    action second:')
                .replace('in g = make Step in g { n <- 43', 'in h = make Step in h { n <- 43'))
    test(p,fail=r'Test.cod:18:21:')
    p.write_text(move.replace('proc observe(', 'proc pair(action x:[-> UInt64] with Parsing in G, '
                    'action y:[-> UInt64] with Parsing in G) -> action[-> UInt64] with Parsing in G '
                    'where [const owner G] { return x <|> y }\nproc observe(').replace('first <|> second','pair(first,second)'))
    test(p,fail='const owner cannot supply allocation access')
    p.write_text(move.replace('    return mark','    (mark <- saved()):void;\n    return mark'))
    test(p,fail='unproved')
    # A driver returning normally without either callback leaves the sum pending.
    for file in ['Need.cod','Dispatch.cod']:
        shutil.copy(home/'reader'/file,path)
    driver = path/'Dispatch.cod'
    driver.write_text(driver.read_text().replace('if (observe()', 'if (observe() == 41:UInt64) return; if (observe()'))
    (path/'Alternative.cod').write_text(body)
    p.write_text('using "std:exceptions" UnexpectedCaseError;\n' + source.replace('(mark <- chosen()):void;',
                 'try { (mark <- chosen()):void } catch (err:const UnexpectedCaseError) { return mark };'))
    test(p,'99')
    print('Owner, supply, pending result and source controls',counts)
