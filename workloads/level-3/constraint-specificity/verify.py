#!/usr/bin/env python3
"""Exercise actual CoD calls. The model predicts observations only."""
from collections import Counter
from itertools import permutations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

import model

here = Path(__file__).resolve().parent
work = Path(sys.argv[1]).resolve()
base = work/'base/build/bin/cod-booter'
trial = work/'trial/build/bin/cod-booter'
modes = ('--check-declarations', '--emit-c-provider', '--run')
totals = Counter()
later = 'func later() -> UInt64 { return (2:Int64) }\n'
ambiguous = 'ambiguous ordinary method selection'
absent = 'no selected knowhow implementation'
duplicate = 'duplicate signature in ordinary method family'
mismatch = 'return expects UInt64, got Int64'


def check(label, result=None, errors=(), *, tool=trial, src='Client.cod', commands=modes,
          maxima=(), limit=None):
    for mode in commands:
        args = [tool]
        if limit:
            args += ['--max-diagnostics', str(limit)]
        with TemporaryDirectory(dir=root) as provider:
            args += [mode, src]
            if mode == '--emit-c-provider':
                args.append(provider)
            p = run(args, cwd=root, capture_output=True, text=True, timeout=15)
            files = list(Path(provider).iterdir())
            detail = (label, args, p.returncode, p.stdout, p.stderr)
            if errors:
                assert 0 < p.returncode < 64 and not p.stdout and not files, detail
                assert all(err in p.stderr for err in errors), detail
                if maxima:
                    notes = [line.split(' requires ')[-1] for line in p.stderr.splitlines()
                             if 'maximal candidate' in line]
                    assert sorted(notes) == sorted(maxima), detail
                if limit:
                    assert len([s for s in p.stderr.splitlines() if ': error:' in s]) == limit, detail
                if mismatch in errors:
                    assert p.stderr.index(errors[0]) < p.stderr.index(mismatch), detail
            else:
                assert p.returncode == 0 and not p.stderr, detail
                assert p.stdout.split() == (result.split() if mode == '--run' else []), detail
                if mode == '--emit-c-provider':
                    assert (Path(provider)/'cod_providers.c').stat().st_size, detail
            totals[tool == trial,mode,bool(errors)] += 1


def write(file, text):
    (root/(file+'.cod')).write_text(text)


client = (here/'Client.cod').read_text()
header, first, third = (here/'Routes.cod').read_text().split('export proc ')
methods = {1:first, 3:third, 5:third.replace('SameSeal[A]', 'SameSeal[B]'),
           7:third.replace('SameSeal[A]', 'SameSeal[A], SameSeal[B]')}
for key in [5,7]:
    methods[key] = methods[key].replace('31:',f'{key}1:').replace('30:',f'{key}0:')


def family(order):
    return header+''.join('export proc '+methods[x] for x in order)


def use(a, b, direct, equal):
    text = client if a & 1 else client.replace(', HasSerial','')
    if a & 2:
        text = 'using "./Plant.cod" SameSeal;\n'+text
    if not equal:
        selection = '{ Manifest, SealMatch }' if direct else 'Manifest'
        text = 'using "./Manifest.cod" '+selection+';\n'+text.replace('y = make Scan','y = make Manifest')
        if b & 1:
            text = 'using "./ManifestSerial.cod" HasSerial;\n'+text
        if b & 2:
            text = 'using "./ManifestSeal.cod" SameSeal;\n'+text
    return text


def trace(world, winner):
    a, b, direct, equal = world
    if equal:
        return f'{winner}0' if a & 2 else f'3 7 {winner}1'
    return f'9 {winner}1'


crossed = ('SealMatch[A,B], SameSeal[A]', 'SealMatch[A,B], SameSeal[B]')


def matrix(all_orders=False):
    summary = Counter()
    for number,world in enumerate(model.worlds()):
        if len(sys.argv) == 6 and number % int(sys.argv[5]) != int(sys.argv[4]):
            continue
        write('Client', use(*world))
        for subset in model.families():
            best = model.select(subset, world)
            for order in permutations(subset) if all_orders else [subset]:
                write('Routes', family(order))
                errors = (ambiguous,) if len(best)>1 else () if best else (absent,)
                expected = trace(world,next(iter(best))) if len(best)==1 else None
                check((world,order),expected,errors,commands=['--run'],maxima=crossed if len(best)>1 else ())
                summary[len(best)] += 1
    print('native hosted matrix',summary)


def scanner():
    for world in [(1,1,False,True),(3,3,False,True),*[(a,b,True,False) for a in (0,2) for b in (0,2)]]:
        text = use(*world)
        for rename in (False,True):
            caller = text.replace('route;', 'route as classify;').replace('route(', 'classify(') if rename else text
            write('Client',caller)
            for order in ((1,3),(1,3,5),(1,3,5,7)):
                for reverse in (False,True):
                    seq = order[::-1] if reverse else order
                    write('Routes',family(seq))
                    best = model.select(seq,world)
                    if len(best)>1:
                        check((world,seq,rename),errors=(ambiguous,),maxima=crossed)
                    else:
                        check((world,seq,rename),trace(world,next(iter(best))))
    for equal in [(1,1,False,True),(3,3,False,True)]:
        twice = use(*equal).replace('using symbol','using "./Routes.cod" route as classify;\nusing symbol')
        write('Client',twice.replace('return route(x,y)','behave @print(route(x,y)); return classify(x,y)'))
        write('Routes',family((1,3)))
        check('two names', ' '.join([trace(equal,3)]*2))


def install():
    for f in here.glob('*.cod'):
        write(f.stem,f.read_text().replace('defaults via','derives from'))


def diagnostics():
    tied = family((1,3,5))
    write('Routes',tied)
    write('Client',client+later)
    check('recovered tie',errors=('Client.cod:8:12: error: '+ambiguous,'Client.cod:12:33:',mismatch),
          commands=modes[:2],maxima=crossed)
    check('capped tie',errors=(ambiguous,),commands=modes[:2],maxima=crossed,limit=1)
    check('hosted tie',errors=(ambiguous,),commands=modes[2:],maxima=crossed)
    write('Client',use(0,0,False,True)+later)
    check('absent and later',errors=(absent,mismatch),commands=modes[:2])
    write('Other',(here/'Plant.cod').read_text().replace('!=','=='))
    write('Client','using "./Other.cod" SameSeal;\n'+use(3,0,False,True)+later)
    check('invalid proof',errors=('multiple selected knowhow',mismatch),commands=modes[:2])
    check('invalid proof',errors=('multiple selected knowhow',),commands=modes[2:])
    # The first method can run on its own. Incoherent evidence needed by
    # the second must still diagnose rather than leave that first winner.
    write('Client','using "./Other.cod" SameSeal;\n'+use(2,0,True,False))
    write('Routes',family((1,3)))
    check('no fallback on incoherence',errors=('multiple selected knowhow',))
    write('Client',client.replace('route(x,y)','1:UInt64'))
    for order in [(1,3),(3,1)]:
        one = family(order).replace('A, B,','T,').replace('const A','const T').replace('const B','const T')
        one = one.replace('A,B','T,T').replace('SameSeal[A]','SameSeal[T]')
        write('Routes',one)
        site = 'Routes.cod:7:8: error: '+duplicate
        check('unused duplicate',errors=(site,),src='Routes.cod')
        check('selected but unused',errors=(site,))
        write('Routes',one+later)
        check('later in producer',errors=(site,'Routes.cod:12:33:',mismatch),commands=modes[:2],src='Routes.cod')
        check('capped producer',errors=(site,),commands=modes[:2],src='Routes.cod',limit=1)
    # One signature can force the same application in two spellings.
    alpha = third.replace('SameSeal[A]', 'Also[A]').replace('const owner L','const owner W').replace('in L','in W')
    write('Routes','using "./Vendor.cod" SameSeal as Also;\n'+header+'export proc '+third+'export proc '+alpha)
    check('unused synonym',errors=(duplicate,),src='Routes.cod')


def variations():
    for seq in [(1,3),(3,1),(1,5,3,7),(7,3,5,1)]:
        marker = max(seq)
        candidate = family(seq)
        equivalent = candidate.replace('SealMatch[A,B], SameSeal[A], SameSeal[B]',
                                       'SameSeal[B], SameSeal[A], SealMatch[A,B]')
        for arg in 'AB':
            equivalent = equivalent.replace(f'SealMatch[A,B], SameSeal[{arg}]',
                                             f'SameSeal[{arg}], SealMatch[A,B]')
        renamed = equivalent.replace('SameSeal,','SameSeal as Seal,').replace('SameSeal[','Seal[')
        renamed = renamed.replace('accepts,','accepts as test_pair,').replace('accepts(a,b)','test_pair(a,b)')
        renamed = renamed.replace('∀[','forall [').replace('const A','const U').replace('const B','const V')
        renamed = renamed.replace('A, B,','U, V,').replace('[A,B]','[U,V]').replace('[A]','[U]').replace('[B]','[V]')
        for variant in [equivalent,renamed]:
            write('Routes',variant)
            for world in [(1,0,False,True),(3,0,False,True),(3,2,True,False),(1,1,True,False)]:
                write('Client',use(*world))
                check(('permutation',seq,world),trace(world,marker))
    write('Routes',family((3,1)))
    write('Client',client.replace('17:UInt64; plant <- 7','19:UInt64; plant <- 7'))
    check('different serial','3 7 30')
    write('Client',use(3,0,False,True).replace('plant <- 7','plant <- 3'))
    check('same plant','31')
    write('Client',use(1,1,True,False).replace('17:UInt64; plant <- 7','19:UInt64; plant <- 7'))
    check('different manifest','9 30')


def inspect(requirements, value):
    return f"""export proc inspect(a:const T in L, b:const T in R) -> UInt64
    ∀[T, {requirements}, const owner L, const owner R] {{
    return {value}:UInt64
}}
"""


def fallback():
    choices = [inspect('SameSeal[T]',1),inspect('HasSerial[T]',2)]
    for order in (choices,choices[::-1]):
        for a in [1,2,3]:
            write('Client',use(a,0,False,True).replace('route','inspect'))
            write('Routes',header+''.join(order))
            if a==2:
                check('plant only','1')
            else:
                check('fallback adds no rank',errors=(ambiguous,),maxima=('SameSeal[T]','HasSerial[T]'))
            write('Routes',header+''.join(order)+inspect('HasSerial[T], SameSeal[T]',3))
            check('explicit joint','1' if a==2 else '3')


def prerequisites():
    # The older Policy parameters are ordinary value types throughout.
    # Use the same rules and bodies as 54bf281 with #82 declarations.
    def prior(stem):
        return (here.parent/'action-contracts/rank'/(stem+'.cod')).read_text().replace('where [','∀[')

    heads = prior('Heads').replace('Parser[M] {','Parser[M] ∀[Monad[M], Alternative[M]] {')
    extra = """export knowhow Recover[M] ∀[Parser[M]] {
    export proc repair(a:const M in G, b:const M in R) -> UInt64 ∀[const owner G, const owner R]
}
"""
    write('Trace',prior('Trace'))
    write('Rules',prior('Rules').replace('Alternative, Parser','Alternative, Parser, Recover')+"""
export knowhow Recover[Policy] {
    export proc repair(a:const Policy in G, b:const Policy in R) -> UInt64 ∀[const owner G, const owner R] {
        return a.code + @trace
    }
}
""")
    caller = prior('Caller').replace('Alternative, Parser','Alternative, Parser, Recover')
    pre,ordinary,retry = prior('Select').replace('ordinary, retry','ordinary, retry, Recover, repair').split('export proc ')
    repair = retry.replace('Parser[M]','Recover[M]').replace('retry(a,b)','repair(a,b)')

    for reverse in [False, True]:
        def pair(x,y):
            return pre+'export proc '+(y if reverse else x)+'export proc '+(x if reverse else y)
        write('Heads', heads+extra)
        write('Client',caller)
        for requirements in ['Recover[M]', 'Recover[M], Parser[M]',
                             'Recover[M], Parser[M], Monad[M], Alternative[M]']:
            write('Select',pair(ordinary,repair.replace('Recover[M]',requirements)))
            check('transitive','71')
        write('Client',caller.replace('effect @trace <- 30:UInt64;', ''))
        check('no retry on missing supply',errors=('symbol supply is unproved',))
        for removed in [', Recover','Alternative, Parser, Recover']:
            write('Client',caller.replace(removed,'' if removed==', Recover' else 'Parser, Recover'))
            check('missing mandatory evidence','41')
        write('Select',pair(ordinary,retry))
        write('Client',caller)
        check('parser','71')
        write('Client',caller.replace(', Parser, Recover',''))
        check('no converse','41')
        write('Client',caller.replace('30:UInt64','1:UInt64'))
        check('supply changes operation only','42')
        write('Select',pair(ordinary,retry.replace('Parser[M]','Parser[M], Monad[M]')))
        check('implied Monad','42')
        write('Heads',heads+extra.replace('∀[Parser[M]]','∀[Parser[M], Monad[M]]'))
        write('Select',pair(ordinary,repair).replace(', Recover, repair',', Recover as Restores, repair')
              .replace('Recover[M]','Restores[M]'))
        check('two paths and alias','42')
        write('Select',pair(repair,repair.replace('Recover[M]','Parser[M], Recover[M], Monad[M]')))
        check('repeated path duplicate',errors=(duplicate,),src='Select.cod')
        # Both actuals are Policy, but only the first declaration forces Monad[A].
        def separate(demand,value):
            return inspect(demand,value).removeprefix('export proc ').replace('const T in L','const A in L').replace(
                'const T in R','const B in R').replace('∀[T,','∀[A,B,')
        write('Select',pair(separate('Recover[A]',7),separate('Monad[B]',1)))
        check('wrong role',errors=(ambiguous,),maxima=('Recover[A]','Monad[B]'))
        write('Select',pair(separate('Recover[A]',7),separate('Monad[A]',1)))
        check('same role','7')
        write('Heads',prior('Heads')+extra)
        write('Select',pair(ordinary,retry))
        check('independent heads',errors=(ambiguous,),maxima=('Monad[M]','Parser[M]'))

    # Removing the weak sibling must not drop a prerequisite.
    write('Heads',heads+extra)
    write('Select',pre+'export proc '+retry)
    write('Client',caller.replace('Monad, Alternative, Parser, Recover','Parser'))
    check('old single head without parents','71',tool=base)
    check('single head without parents',errors=(absent,))
    write('Client',caller)
    check('single head with parents','71')
    write('Heads',heads.replace('Monad[M], Alternative[M]','Parser[M]')+extra)
    check('self prerequisite',errors=('Heads.cod:7:30:', 'expected a selected knowhow head'),src='Heads.cod')
    write('Heads',heads.replace('Monad[M], Alternative[M]','Recover[M]')+extra)
    check('cycle',errors=('Heads.cod:7:30:', 'expected a selected knowhow head'),src='Heads.cod')


def capacity():
    heads = ''
    for i in range(32):
        parent = f' ∀[H{i-1}[T]]' if i else ''
        heads += f'export knowhow H{i}[T]{parent} {{ export proc f{i}(a:const T in L) -> UInt64 ∀[const owner L] }}\n'
    write('Chain',heads)
    for depth in [30,31]:
        methods = [inspect(f'H{i}[T]',value).replace('proc inspect','proc request').replace('\n    ', ' ')
                   for i,value in [(0,1),(depth,2)]]
        for order in [methods,methods[::-1]]:
            write('Choose',f'using "./Chain.cod" {{ H0, H{depth} }}\n'+''.join(order))
            check('bounded closure','',src='Choose.cod',
                  errors=() if depth==30 else ('Choose.cod:', 'outside the supported compiler profile'))


def limits():
    write('Vendor',(here/'Vendor.cod').read_text())
    for tool in (base, trial):
        check('guide fallback spelling',errors=('Vendor.cod:22:21:', 'code 30'),tool=tool)
        check('cap action parameter',errors=('Cap.cod:3:13:', 'code 24'),tool=tool,src='Cap.cod')
    install()
    for tool in (base, trial):
        check('original concrete demand','3 7 31',tool=tool)
        write('Client',use(3,0,False,True))
        check('plant override','30',tool=tool)
        write('Client',client.replace('Routes.cod" route','Inspect.cod" matches').replace(
            'return route(x,y)','if (matches(x,y)) return 41:UInt64; return 0:UInt64'))
        check('one original requirement','3 7 41',tool=tool)
        write('Client',client)
    # The old demand-only implementation accepted the unused duplicate.
    write('Routes',family((1,3)).replace('A, B,','T,').replace('const A','const T').replace('const B','const T')
          .replace('A,B','T,T').replace('SameSeal[A]','SameSeal[T]'))
    check('old unused duplicate','',src='Routes.cod',tool=base)
    write('Client',use(1,1,True,False))
    write('Routes',family((1,3)).replace('SealMatch[A,B], SameSeal[A]', 'SameSeal[A], SealMatch[A,B]'))
    check('earlier unrelated witness',errors=("could not prove the generic method's field operations",),tool=base)
    check('written match operation','9 31')
    install()


if __name__ == '__main__':
    with TemporaryDirectory(dir=work) as d:
        root = Path(d)
        install()
        if 'matrix' in sys.argv:
            model.check()
            matrix('all' in sys.argv)
        else:
            limits()
            diagnostics()
            variations()
            fallback()
            prerequisites()
            capacity()
            scanner()
        print(totals)
