"""The same driver inputs and expected observations in all three modes."""
from collections import Counter
from pathlib import Path

import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
work = Path(sys.argv[1]).resolve()
run = here/'run.sh'
modes = ['--check-declarations','--emit-c-provider','--run']
observations = Counter()
atoms = (here/'Atoms.cod').read_text()
selected = (here/'Selected.cod').read_text()
factory = (here/'Factory.cod').read_text()
original = (here/'Compare.cod').read_text()
wide = original.replace('b:[-> ref const Tree in X','b:[-> [const owner K within (X,Y)] ref const Tree in K')
guard = wide.replace('    return sameAtom', '    if (A is not B) { return false };\n    return sameAtom')
third = guard.replace('    return sameAtom', '    const ref z:const Tree in C = saved();\n    return sameAtom')
alias = wide.replace('const ref y:const Tree in B = saved()', 'const ref y = x')
later = 'func later() -> UInt64 { return (2:Int64) }\n'


def direct(s):
    return s.replace('    action saved = keep(keep(read));', '').replace('saved()', 'read()')


relays = (direct, lambda s: s.replace('keep(keep(read))', 'keep(read)'), lambda s: s)


def explicit(clause, s=original):
    return s.replace('a <|> b', '(<|>)(a,b) where [' + clause + ']')


def with_alias(s):
    return s.replace('const ref y:const Tree in B = saved();',
                     'const ref y = x; const ref z:const Tree in C = saved();')


def check(src, output=None, *errors, driver='11001101', stage='slice'):
    assert (output is None) == bool(errors)
    for mode in modes:
        with tempfile.TemporaryDirectory(dir=work) as folder:
            path = Path(folder)
            file = path/'Use.cod'
            file.write_text(src)
            providers = path/'providers'
            providers.mkdir()
            if stage == 'slice':
                cmd = ['bash',run,work,file,driver,mode]
            else:
                (path/'Identity.cod').write_bytes((here/'Identity.cod').read_bytes())
                cmd = [work/stage/'build/bin/cod-booter', mode, file]
            if mode == '--emit-c-provider':
                cmd.append(providers)
            p = subprocess.run(cmd, text=True, capture_output=True, timeout=60)
            if errors:
                ok = (p.returncode in (1,2,8) and not p.stdout and not list(providers.iterdir())
                      and all(error in p.stderr for error in errors))
                if stage == 'slice':
                    ok = ok and p.returncode == 8 and p.stderr.count(': error:') == sum(': error:' in e for e in errors)
            else:
                ok = (not p.returncode and not p.stderr and p.stdout.split() == (output.split() if mode == '--run' else []))
                if mode == '--emit-c-provider':
                    ok = ok and all((providers/('cod_providers.' + ext)).stat().st_size for ext in ['c','h'])
            if not ok:
                raise SystemExit(f'{stage} {driver} {cmd} expected {output or errors}, got {p.returncode}\n'
                                 f'{p.stdout}{p.stderr}\n{src}')
            observations[stage,mode,'reject' if errors else 'accept'] += 1


def ordinary(stage):
    # Compare acquisition, plain loan reception and actual niladic receipt.
    def raw(s, result=None, *errors):
        check(s,result,*errors,stage=stage)
    raw(atoms,'0')
    raw(atoms.replace('43:UInt64','41:UInt64'),'1')
    raw(atoms.replace('sameAtom(x,y)','sameAtom(x,x)'), '1')
    raw(atoms.replace('ref y = make Tree in X','ref y = make Tree in Y'),None,'12:12:', 'code 6')
    raw(atoms.replace('make Tree in X { next = null; atom <- 43:UInt64 }','x'),None,'11:5:', 'code 1')
    raw(atoms.replace('return sameAtom', 'if (X is not Y) { return false }; return sameAtom'),None,
        '12:9:', 'named region checking')
    raw((here/'Prefix.cod').read_text(), None,'1:1:', 'code 7')
    raw(selected,'1')
    raw(selected.replace('y = selected()', 'y = x'),'1')
    raw(selected.replace('ref x = selected()', 'ref x:const Tree in X = selected()'),'1')
    raw(selected.replace('ref x = selected()', 'ref x:const Tree in A = selected()'),None,'16:31:', 'code 1')
    raw(selected.replace('Tree in X] in X','Tree in Y] in X'),None,'15:5:', 'code 5')
    raw(selected.replace('-> ref const Tree in X]', '-> [const owner N within (X,Y)] ref const Tree in N]'),
        None,'15:25:', 'code 20')
    raw(factory,None,'29:5:', 'code 186')
    typed = factory.replace('return make Pair in G { left = a; right = b }',
        'action selection:[-> UInt64] with Parsing throwing Fault in G = make Pair in G { left = a; right = b };\n'
        '    return selection')
    raw(typed,'70 1 1 2 0')
    loan = selected[:selected.index('    const ref holder')] + """    const ref x = get(a);
    const ref y = get(b);
    return sameAtom(x,y)
}
behave @print(if (demo()) { 1:UInt64 } else { 0:UInt64 });
"""
    raw(loan,'0')
    raw(loan.replace('y = get(b)','y = x'),'1')
    for test in ['O is P', 'a is b']:
        compare = loan.replace('b:const Tree in O) -> bool ∀[const owner O]',
                               'b:const Tree in P) -> bool ∀[const owner O,const owner P]').replace(
                               'return a.atom == b.atom', 'return ' + test)
        if stage == 'base':
            raw(compare,None,'6:12:', 'code 1')
        else:
            raw(compare,'1' if test == 'O is P' else '0')
            raw(compare.replace('y = get(b)','y = x'),'1')
            raw(compare.replace('ref b = make Tree in X','ref b = make Tree in Y'),'0')
            raw(compare.replace(' is ', ' is not '),'0' if test == 'O is P' else '1')


def alias_between_calls():
    # x and z are independent. The two observations between invocations
    # are the owner and target equalities of x and its alias y.
    narrow = with_alias(original).replace('sameAtom(x, y)', 'sameAtom(x, z)')
    wide_xy = with_alias(wide)
    wide_xz = wide_xy.replace('sameAtom(x, y)', 'sameAtom(x, z)')
    check(original,'70 1 1 1 1 1',driver='11002101')
    for relay in relays:
        check(relay(narrow),'70 1 1 1 1 2 1 0 0',driver='11001101')
        check(relay(narrow),'70 1 1 1 1 1 1 1',driver='11002101')
        # Even when only x and y are compared, producing z can depart.
        check(relay(wide_xy),'70 1 1 1 1 2 90 91 0',driver='12011901')
        check(relay(wide_xy),'70 1 1 1 1 1 1 1',driver='12012901')
        check(relay(wide_xz) + later,None,'19:24: error: cannot prove one owner',
              '17:31: note: first receipt','18:48: note: this independent receipt',
              '21:33: error: later typed return',driver='12011901')
    check(wide_xy,'70 1 1 1 1 2 0 0 1',driver='12011101')
    check(wide_xy,'70 1 1 1 1 2 80 0',driver='12011001')
    check(wide_xy,'70 1 1 1 1 2 81 0',driver='12011801')
    check(narrow,'70 1 1 1 1 2 1 0 0',driver='11001100')
    check(narrow,'70 1 1 1 1 2 1 0 1',driver='11001111')


def compare():
    unequal = '70 1 1 2 1 0 0'
    equal = '70 1 1 2 1 0 1'
    split = '70 1 1 2 0 0 0'
    missing = '19:24: error: cannot prove one owner'
    notes = ('17:31: note: first receipt', '18:31: note: this independent receipt')
    for relay in relays:
        check(relay(original),unequal)
        check(relay(original),equal,driver='11011101')
        for settings in ['11001101','11011101','12011101']:
            check(relay(wide),None,missing,*notes,driver=settings)
        check(relay(alias),'70 1 1 1 1',driver='12011101')
        check(relay(guard),unequal)
        check(relay(guard),equal,driver='11011101')
        check(relay(guard),split,driver='12011101')
        check(relay(third),'70 1 1 1 1 1 2 0 0 1',driver='12012101')
        check(relay(third.replace('sameAtom(x, y)','sameAtom(x, z)')) + later,None,
            '21:24: error: cannot prove one owner',notes[0],'20:31: note: this independent receipt',
            '23:33: error: later typed return',driver='12012101')
    check(wide + later,None,missing,*notes,'21:33: error: later typed return')
    check(guard.replace('A is not B','A is B'),None,'20:24: error: sameAtom requires one owner but the surviving branch proves different owners',*notes)
    check(wide.replace('sameAtom(x, y)','sameAtom(x, x)'), '70 1 1 2 0 0 1',driver='12011101')
    check(wide.replace('within (X,Y)','within (X,X)'),unequal)
    check(wide.replace('within (X,Y)','within (Y,X,Y)'),None,missing,*notes)
    check(wide.replace('a <|> b','b <|> a'),None,missing,*notes)
    check(guard.replace('a <|> b','b <|> a'),'70 2 2 1 1 1',driver='12011101')
    check(original.replace('Tree in X','Tree in Y'),unequal,driver='22001101')
    check(original.replace('b:[-> ref const Tree in X','b:[-> ref const Tree in Y'),None,missing,*notes)
    check(original,None,'13:12: error: linked target outside second promise',driver='12011101')
    check(original,None,'12:12: error: linked target outside first promise',driver='21011101')
    check(original,'70 1 1 2 1 1 1',driver='11101101')
    check(original,equal,driver='11001111')
    check(original,'70 1 1 2 80 0',driver='11001001')
    check(original,'70 1 2 80 0',driver='11000001')
    check(original,'70 1 81 0',driver='11008101')
    check(original,'70 1 90 91 0',driver='11009101')
    check(original,'70 1 1 2 90 91 0',driver='11001901')
    check(original,'70 1 1 2 81 0',driver='11001801')
    check(original,unequal,driver='11001100')
    check(guard,split,driver='12011100')
    for clause in ['Tree, g','Tree -> T','g -> G,Tree -> T','Tree,g -> G']:
        check(explicit(clause),unequal)
    check(original.replace('keep(read)','keep(read) where [g -> G,Tree -> T]'),unequal)
    check(original.replace('set S','set Bound').replace('within S','within Bound'),unequal)
    check(original.replace('∃[','[').replace('∀[','forall ['),unequal)
    check(explicit('X -> S'),None,'15:42: error: owner set is collected')
    check(explicit('Tree,g,X'),None,'15:44: error: only two public slots')
    check(explicit('Tree,g -> G,X -> S'),None,'15:54: error: owner set is collected')
    check(explicit('Other,g'),None,'15:37: error: expected the inferred tree type')
    check(explicit('Tree,Y'),None,'15:42: error: expected the inferred receiver owner')
    check(explicit('Tree -> T, Tree -> T'),None,'15:48: error: expected the inferred tree type once')
    check(explicit('g -> G,Tree'),None,'15:44: error: positional argument after out-of-order')
    check(original.replace('keep(read)','keep(read) where [X -> U]'),None,'16:48: error: owner set is collected')
    check(original.replace('b:[-> ref const','b:[-> ref'),None,'13:22: error: outside the declaration slice')
    check(original.replace('b:[-> ref const Tree in X] with Parsing throwing Fault in g',
                           'b:[-> ref const Tree in X] with Parsing throwing Fault in X'),None,
          '13:70: error: outside the declaration slice')


for name in ['base','trial']:
    ordinary(name)
    print(name,{(m,k):n for (stage,m,k),n in observations.items() if stage == name},flush=True)
compare()
alias_between_calls()
print('slice',{(m,k):n for (stage,m,k),n in observations.items() if stage == 'slice'})
