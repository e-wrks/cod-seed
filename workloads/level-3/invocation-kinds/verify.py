#!/usr/bin/env python3
"""Run from the repository root with the directory built by prepare.sh."""
from collections import Counter
from itertools import product
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
work = Path(sys.argv[1]).resolve()
booter = work/'base/build/bin/cod-booter'
relay = (here/'Relay.cod').read_text()
roots, parse, empty, fault = [(here/(name+'.cod')).read_text()
                              for name in ('Roots','Parse','Empty','Fault')]
supply = (here/'Supply.cod').read_text()
commands = ('--check-declarations', '--emit-c-provider', '--run')
counts = Counter()


def run(code, expected=None, *, reject=(), native=False, modes=commands, library=relay):
    src = tmp/'Client.cod'
    src.write_text(code)
    (tmp/'Relay.cod').write_text(library)
    for mode in modes:
        args = [booter, mode, src] if native else ['bash',here/'run.sh',work,src,mode]
        with tempfile.TemporaryDirectory(dir=tmp) as dest:
            if mode == '--emit-c-provider':
                args.append(dest)
            p = subprocess.run(args, text=True, capture_output=True,
                               env=dict(os.environ, RELAY=str(tmp/'Relay.cod')), timeout=15)
            observed = (p.returncode, p.stdout, p.stderr, code)
            if reject:
                assert p.returncode in range(1, 64) and not p.stdout, observed
                if 'conflicting result dependency' in p.stderr:
                    assert p.returncode == 8 and p.stderr.count(': note: result uses input') == 2, observed
                assert all(piece in p.stderr for piece in reject), observed
                assert not list(Path(dest).iterdir()), observed
            else:
                assert p.returncode == 0 and not p.stderr, observed
                if mode == '--emit-c-provider':
                    assert (Path(dest)/'cod_providers.c').stat().st_size > 0
                if mode == '--run':
                    assert p.stdout.split() == str(expected).split(), observed
            counts['native' if native else 'closed',mode,bool(reject)] += 1
    return p.stdout


def conflict(code, marker, required, supplied, component=1):
    at = code.index(marker) + len(marker)
    column = len(code[:at].rsplit("\n",1)[-1].encode())+1
    site = f"{code[:at].count(chr(10))+1}:{column}:"
    notes = (site+' error: conflicting result dependency', f'component {component},',
             'result uses input '+required, 'result uses input '+supplied)
    run(code, reject=notes, modes=('--lower',*commands))
    n = code.count('\n')+1
    run(code+'func later() -> UInt64 { return (2:Int64) }\n',
        reject=notes+(f'{n}:33: error: later typed return',))


def root_pair(order, one, two, left, right):
    # Independently rename the method's input roles. Both public inputs
    # are still Roots[L,R]. The declaration order is a separate dimension.
    lines = roots.splitlines()
    for i, line in enumerate(lines):
        if 'Step in G).' in line:
            private, deps = one, left
        elif 'Flip in G).' in line:
            private, deps = two, right
        elif 'action inspect:' in line or 'action reverse:' in line:
            deps = left if 'inspect:' in line else right
            lines[i] = line.split(' -> Roots')[0] + ' -> Roots[' + ','.join(deps) + \
                '] ∀[const owner ' + ',const owner '.join(order) + ']] with Parsing in g =' + line.split(' =')[1]
            continue
        else:
            continue
        mapping = dict(zip('LR',private))
        lines[i] = line.split('pair:Roots')[0]+'pair:Roots['+','.join(private)+']) -> Roots['+ \
            ','.join(map(mapping.get,deps))+'] ∀['+line.split(' ∀[')[1]
        field = dict(L='pair.before',R='pair.after')
        lines[i+2] = '    return { '+field[deps[0]]+' -> before, '+field[deps[1]]+' -> after }'
    text = '\n'.join(lines)+'\n'
    text = text[:text.index('    action forward')] + text[text.index('    view split'):]
    text = text.replace('forward(split) where [a,b]', 'd(split) where ['+('a,b' if order=='LR' else 'b,a')+']')
    text = text.replace('backward(split)', 'r(split)')
    values = dict(L=41,R=31)
    for name, deps in [('direct',left), ('turned',right)]:
        text = re.sub(r'assert '+name+r'\.before.*', f'assert {name}.before.atom == {values[deps[0]]} && '
                      f'{name}.after.atom == {values[deps[1]]};', text)
    return text


def matrix():
    agree = hidden = by_set = 0
    for order, one, two, left, right in product(('LR','RL'),('UV','VU'),('UV','VU'),
                                                  ('LL','LR','RL','RR'),('LL','LR','RL','RR')):
        text = root_pair(order,one,two,left,right)
        answer = '41 41' if right[1]=='L' else '31 31'
        run(text,answer,modes=['--run'])
        demand = text.replace('    view split', '    action pair = chooseReader(flag,d,r);\n    view split')
        if left == right:
            run(demand,answer)
            agree += 1
        else:
            first = 1 if left[0]!=right[0] else 2
            run(demand,reject=('conflicting result dependency',f'component {first},'))
            by_set += set(left)==set(right)
            for a,b in [(1,2),(2,1),(1,1)]:
                owners = dict(L=a,R=b)
                equal = list(map(owners.get,left))==list(map(owners.get,right))
                assert equal == (a==b)
                hidden += equal
    assert (agree,hidden,by_set) == (32,96,16)
    print('128 independent paired executions, 32 shared A accepted, 96 rejected. Model hides',hidden,by_set)


def probes():
    # The kinded declaration does not enter the ordinary booter, even
    # without a client. Move just the concrete signature across the module
    # boundary to isolate a second, independent stop.
    run(relay, native=True, reject=('1:42:', 'code 20'))
    run(roots, native=True, reject=('Relay.cod:1:42:', 'code 20'))
    run((here/'Provider.cod').read_text(), '', native=True)
    (tmp/'Provider.cod').write_text((here/'Provider.cod').read_text())
    imported = (here/'RelayClient.cod').read_text()
    for call in ['passD(x)', 'x']:
        run(imported.replace('passD(x)',call),native=True,
            reject=('2:14:', 'generic call instantiation'))
    old = (here.parent/'singleton-choice/Identity.cod').read_text()
    (tmp/'Identity.cod').write_text(old)
    for src, expected in [(empty,'70 41 41'),(fault,'70 41 90 91')]:
        run(src.replace('Relay.cod" { keep, chooseReader }','Identity.cod" keep'),expected,native=True)
    simple = re.sub('    action (forward|backward).*\n','',roots)
    simple = simple.replace('forward(split)','d(split)').replace('backward(split)','r(split)')
    run(simple,'41 41')
    run(simple.replace('Relay.cod" { keep, chooseReader }','Identity.cod" keep'),
        native=True, reject=('34:21:', 'code 2'))
    written = (here/'Written.inc').read_text()
    offset = written.index('proc passP')
    r = roots.split('\n',1)[1].replace('proc compare',written[:offset]+'proc compare')
    p = parse.split('\n',1)[1].replace('proc exercise',written[offset:]+'proc exercise')
    for name, suffix in [('inspect','D'), ('reverse','R')]:
        r = r.replace(f'keep(keep({name}))',f'pass{suffix}(pass{suffix}({name}))')
    r = r.replace('chooseReader(flag,d,d)','selectD(flag,d,d)').replace('chooseReader(flag,r,r)','selectR(flag,r,r)')
    p = p.replace('keep(keep(chooseReader','passP(passP(selectP')
    for label, written_module, client in [('Roots',r,roots),('Parse',p,parse)]:
        sections = []
        for source in (written_module,run(client,modes=['--lower'])):
            src, obj, text = tmp/'Cost.cod', tmp/'Cost.o', tmp/'section'
            src.write_text(source)
            subprocess.run([booter,src,obj],check=True)
            subprocess.run(['objcopy','--dump-section',f'.text={text}',obj],check=True)
            sections.append(text.read_bytes())
        print(label, '.text lengths', *map(len,sections), 'identical',sections[0]==sections[1])
    run(r,'41 41',native=True)
    run(p,observed,native=True)
    run(r.replace('selectD(flag,d,d)','selectD(flag,d,r)'), native=True,
        reject=('action result component depends on a different input owner',))
    print('Written helper bytes',len(written[:offset].encode()),len(written[offset:].encode()))
    print('Written modules',len(r.encode()),len(p.encode()),'bytes')


observed = '70 1 1 1 6 70 7 7 7 12'
opposite = '70 7 7 7 12 70 1 1 1 6'


def sessions():
    # A marking helper and a provider-only edit to the selector distinguish
    # actual helper bodies from erasure and selection by preparation order.
    for src, expected in [(roots,'41 41'),(parse,observed),(empty,'70 41 41'),(fault,'70 41 90 91')]:
        run(src,expected)
        closed = run(src,modes=['--lower'])
        copies = re.findall(r'proc \w+_closed_.*?\n}',closed,re.S)
        print('client, helper copies, helper bytes, closed module',
              len(src.encode()),len(copies),sum(len(c.encode())+1 for c in copies),len(closed.encode()))
        assert len(copies)==(4 if src==roots else 2 if src==parse else 1)
    run(empty,'80 80 70 41 41',library=relay.replace('    return x','    behave @print(80:UInt64); return x'))
    run(parse,opposite,library=relay.replace('return x }\n    return y','return y }\n    return x'))
    run(parse,opposite,library=relay.replace('if (first)', 'if (!first)'))
    run(parse, observed, library=relay.replace('first:bool','ready:bool').replace('(first)','(ready)'))
    run(parse.replace('useA,left,right','useA,right,left'),opposite)
    run(parse.replace(' where [n2 -> N,s2 -> S,p2 -> P]',''),observed)
    run(parse.replace('chosen(it);','chosen(it) where [s,p,n];').replace('n2 -> N,s2 -> S,p2 -> P','s2,p2,n2'),observed)
    run(parse.replace('n2 -> N,s2 -> S,p2 -> P','p2,s2,n2'),reject=('actual owner disagrees',))
    run(parse.replace('n2 -> N,s2 -> S,p2 -> P','n -> N,s2 -> S,p2 -> P'),reject=('actual owner disagrees',))
    run(empty.replace('return twice()', 'return twice() where [g]'),reject=('generic call instantiation',))
    run(fault.replace('41:UInt64 };','42:UInt64 };'), '70 42 42')
    run(fault.replace('try { return twice() } catch (f:const Fault) { return f.mark }','return twice()'),
        reject=('checked exception must be caught or declared',))
    run(supply,'70 41 50')
    run(supply.replace('effect @bias <- 9:UInt64;', ''),reject=('symbol supply is unproved',))
    # Renaming the public slots of the result type and reversing their
    # application together keeps the field origins executable.
    def swapped_output(text):
        return text.replace('view Parsed[owner S, owner N]', 'view Parsed[owner N, owner S]').replace(
            'Parsed[S,N]', 'Parsed[N,S]')
    run(swapped_output(parse),observed)
    # Both nominal results preserve their exact dependency order at a
    # typed client even if the future contexts are never built.
    for src, marker, typ, source, a, b in [
        (roots,'    action forward','inspect','r','1 (L)','2 (R)'),
        (parse,'    behave @print(70','left','chosen','1 (S)','3 (N)')]:
        line = next(row for row in src.splitlines() if 'action '+typ+':' in row)
        annotation = line.split(' = ')[0].replace('action '+typ+':','action client:')
        prefix = src[:src.index(marker)]
        if src == parse:
            prefix = swapped_output(prefix)
        conflict(prefix+annotation+' = '+source+';\n    return 1:UInt64\n}\n',annotation+' = ',a,b)
    # Correct assignment to an annotated client is independently unsupported.
    correct = roots.replace('    action forward',next(x for x in roots.splitlines() if 'action inspect:' in x)
                            .replace('inspect:', 'client:').replace('= reader;', '= d;')+'\n    action forward')
    run(correct,modes=['--lower'])
    run(correct,reject=('generic call instantiation',))
    run(correct.replace('= d;','= reader;'),'41 41')


def pairs():
    one, two = [line for line in roots.splitlines() if ' = keep(keep(' in line]
    run(roots.replace(one+'\n'+two,two+'\n'+one),'41 41')
    swapped = roots.replace('roots(x,y)','roots(y,x)').replace('[a,b]','[b,a]').replace('b -> R,a -> L','a -> R,b -> L')
    swapped = swapped.replace('41 && direct.after.atom == 31','31 && direct.after.atom == 41')
    swapped = swapped.replace('31 && turned.after.atom == 41','41 && turned.after.atom == 31')
    run(swapped,'31 31')
    shared = roots.replace('roots(x,y)','roots(x,z)').replace('[a,b]','[a,a]').replace('b -> R','a -> R').replace('31','43')
    run(shared,'41 41')
    unread = roots.split('    view split')[0]+'    return 1:UInt64\n}\n'
    for context in [roots,shared,unread]:
        for first,second,need,have in [('d','r','1 (L)','2 (R)'),('r','d','2 (R)','1 (L)')]:
            marker = 'action forward = chooseReader(flag,'+first+','
            conflict(context.replace('action forward = chooseReader(flag,d,d)',marker+second+')'),marker,need,have)
    second = root_pair('LR','UV','UV','LL','LR').replace('    view split','    action clash = chooseReader(flag,d,r);\n    view split')
    conflict(second,'action clash = chooseReader(flag,d,','1 (L)','2 (R)',2)
    different = root_pair('LR','UV','UV','LR','LR').replace('    view split','    action duo = chooseReader(flag,d,r);\n    view split')
    run(different,'31 31')
    run(different.replace('d(split)','duo(split)'),reject=('common prepared entry',))


def contracts():
    renamed = re.sub(r'\b(W|A|P|X|G|M)\b',lambda match:'New'+match[1],relay)
    run(roots,'41 41',library=renamed)
    run(roots,'41 41',library=relay.replace('∀','forall'))
    run(roots.replace('keep','passReader').replace('chooseReader','selectReader'),'41 41',
        library=relay.replace('keep','passReader').replace('chooseReader','selectReader'))
    for malformed in [relay.replace('owners W','W'),relay.replace('result A','A'),
                      relay.replace('result A[W','result A[P'),relay.replace('y:[P... -> A','y:[P... -> B')]:
        run(empty,library=malformed,reject=('error:',))
    run(roots.replace('-> Roots[R,L]','-> Roots[L,Z]'),reject=('unbound result role',))
    for part,edit,reason in [('const owner L,const owner R','const owner R,const owner L','public order'),
                             ('const owner R','owner R','authority'),('Parsing','Other','family'),
                             ('in g','in a','receiver owner'),('in g','throwing Fault in g','checked departure')]:
        line = next(row for row in roots.splitlines() if 'action reverse:' in row)
        run(roots.replace(line,line.replace(part,edit)).replace('(flag,d,d)','(flag,d,r)'),reject=(reason,))


def introducers():
    # Vary only the two public action signatures. Keep method declarations,
    # private names and the original sites of the uses unchanged.
    def marks(text, first, second):
        for names, mark in [('left|inspect', first), ('right|reverse', second)]:
            text, count = re.subn(r'(    action (?:'+names+r'):[^\n]+)∀', r'\1'+mark, text)
            assert count == 1
        return text

    def public_name(text):
        return ''.join(re.sub(r'\bR\b', 'forall', line) if line.startswith(
            ('    action inspect:', '    action reverse:', '    view turned ')) else line
            for line in text.splitlines(keepends=True))

    spellings = ('∀', 'forall ')
    plain = run(parse, modes=['--lower'])
    for first, second in product(spellings, repeat=2):
        # Edit after lowering too, bypassing the checker entirely.
        run(marks(plain, first, second), observed, native=True)
        client = marks(parse, first, second)
        run(client, observed)
        independent = client.replace('action chosen = keep(keep(chooseReader(useA,left,right)));',
            'action chosen = keep(keep(left));\n    action nextRead = keep(keep(right));')
        independent = independent.replace('chosen(two)', 'nextRead(two)')
        run(independent, '70 1 1 7 12 70 1 1 7 12')
        closed = run(independent, modes=['--lower'])
        assert closed.count('proc keep_closed_') == 1
        assert closed.count('keep_closed_1(keep_closed_1(') == 2

        pair = marks(roots, first, second)
        for text, role in [(pair, 'R'), (public_name(pair), 'forall')]:
            run(text, '41 41')
            assert run(text, modes=['--lower']).count('proc keep_closed_') == 2
            conflict(text.replace('(flag,d,d)', '(flag,d,r)'), 'action forward = chooseReader(flag,d,',
                     '1 (L)', f'2 ({role})')
            inspect = next(line for line in text.splitlines() if 'action inspect:' in line)
            duplicate = text.replace(inspect, inspect.replace('const owner L,', 'const owner '+role+','))
            run(duplicate, reject=('31:', 'duplicate invocation owner'))

    # Matching syntax must not hide a changed declaration. Keep the name
    # forall and use the other introducer on just the second reader.
    pair = public_name(marks(roots, '∀', 'forall ')).replace('(flag,d,d)', '(flag,d,r)')
    for clause in ['const owner forall,const owner L', 'const owner L,owner forall']:
        run(pair.replace('forall [const owner L,const owner forall]', 'forall ['+clause+']'),
            reject=('different input correspondence, authority or public order',))
    # A name change at just one action still changes its public contract.
    original = next(line for line in roots.splitlines() if 'action inspect:' in line)
    renamed = next(line for line in pair.splitlines() if 'action inspect:' in line)
    run(pair.replace(renamed, original), reject=('different input correspondence, authority or public order',))
    for mark in spellings:
        source = relay.replace('∀',mark)
        for slot in ('W','M'):
            renamed = re.sub(r'\b'+slot+r'\b','forall',source)
            run(roots, '41 41', library=renamed)
        collision = re.sub(r'\b(W|M)\b','forall',source)
        run(roots, library=collision, reject=('distinct kind parameters required',))


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(dir=work) as d:
        tmp = Path(d)
        introducers()
        probes()
        sessions()
        pairs()
        contracts()
        matrix()
        print(counts)
