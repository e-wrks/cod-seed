"""Run the actual CoD sources through a private compiler, including expected stops."""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess as sp
import sys

here = Path(__file__).resolve().parent
native = here/'native'
parser = here/'parser'
prev = here.parent/'action-contracts/native'
tool = Path(sys.argv[1]).resolve()
effects = Path(sys.argv[2]).resolve()
installed = Path('build/checked/bin/cod-booter').resolve()
wanted = set(sys.argv[3:])
passed = []
failed = []


def prefix(name):
    path = work/name
    sp.run(['bash', here/'prefix.sh', tool, path], check=True)
    return path/'bin/cod-booter', path/'lib/cod/monad/__modu__.cod'


def case(name, source, result='', error='', compiler=None):
    if wanted and name not in wanted:
        return
    if isinstance(source, str):
        file = work/(name+'.cod')
        file.write_text(source)
    else:
        file = source
    output = work/'out'/name
    output.mkdir()
    for mode in ['--check-declarations', '--emit-c-provider', '--run']:
        args = [compiler or current, mode, file]
        if mode == '--emit-c-provider':
            args.append(output)
        p = sp.run(args, cwd=work, capture_output=True, text=True)
        if error:
            ok = p.returncode in (1,2,6,8) and error in p.stderr
        else:
            ok = p.returncode == 0 and p.stdout.split() == (result.split() if mode == '--run' else [])
        if not ok:
            failed.append(name)
            print('unexpected',name,mode,p.returncode,p.stderr[:340],p.stdout[:140],flush=True)
            return
    passed.append(name)
    print(name, error or result.strip().replace('\n',' ') or 'accepted', flush=True)


def read(name):
    return (native/(name+'.cod')).read_text()


def signatures():
    for path in [prev/'PolicyTypes.cod', prev/'Counted.cod', native/'Twice.cod',
                 native/'Triple.cod', native/'Ordinary.cod', native/'Parsing.cod']:
        shutil.copy(path,work)
    head = read('Monad')
    module.write_text(head)
    bad = 'does not satisfy the required knowhow signature'
    absent = 'no selected knowhow implementation'
    body = 'no completed body'
    ordinary = read('Ordinary')
    case('Head',module)
    case('Prerequisite',head+(prev/'Parser.cod').read_text(),
         error='module declaration is outside')
    case('Twice',work/'Twice.cod')
    case('Ordinary',work/'Ordinary.cod')
    case('Parsing',work/'Parsing.cod')
    case('WrongInput',ordinary.replace('[A -> B]', '[B -> B]'),error=bad)
    case('WrongResult',ordinary.replace('-> action[-> B]', '-> action[-> A]'),error=bad)
    case('WrongFamily','type Other;\n'+ordinary.replace('with Ordinary throwing X | Y','with Other throwing X | Y'),error=bad)
    case('WrongEffect',ordinary.replace('X | Y in G where','X | X in G where'),error=bad)
    case('OmittedEffect',ordinary.replace('X | Y in G where','X in G where'),error=bad)
    case('WrongAccess',ordinary.replace('Y, owner G] {','Y, const owner G] {'),error=bad)
    case('AliasBinder',ordinary.replace(' A]', ' T]').replace('[A','[T'))
    run = read('Run')
    case('OnlyImport',run[:run.index('data Initial')].replace('@print', '@print;')+'behave @print(41:UInt64);','41')
    case('Missing',run.replace('{ Ordinary, Monad }','Ordinary'),error=absent)
    case('DirectOperation',run.replace('using "./Twice.cod" twice','using "monad" (>>=)').replace(
        'twice(x,to_number,to_bit)','x >>= to_number >>= to_bit'),error=absent)
    case('OrdinaryDemand',run,error=body)
    case('ParsingDemand',run.replace('Ordinary','Parsing'),error=body)
    case('ParserChoice','using "monad" (<|>);\n'+run.replace('Ordinary','Parsing').replace(
        'Monad }','Monad, Alternative }').replace('to_bit);','to_bit) <|> x;'),error=body)
    for name in ['OneBind','Identity']:
        shutil.copy(native/(name+'.cod'),work)
    once = run.replace('Twice.cod" twice','OneBind.cod" link').replace(
        'twice(x,to_number,to_bit)','link(x,to_number)').replace('if (result())','if (result() != 0:UInt64)')
    case('OneBindUse',once,error='generic call instantiation')
    case('IdentityUse',run.replace('Twice.cod" twice','Identity.cod" keep').replace(
        'twice(x,to_number,to_bit)','keep(x)'),error='generic call instantiation')
    case('Slot',run.replace('to_bit);','x);'),error='code 2)')
    case('Mixed','using "./PolicyTypes.cod" Parsing\n'+run.replace('Bit <: Ordinary','Bit <: Parsing').replace(
        'bit:[UInt64 -> bool] with Ordinary','bit:[UInt64 -> bool] with Parsing'),error='code 2)')
    case('Foreign',run.replace('    action to_bit','    own region other:Grammar <- make region {};\n    action to_bit').replace(
        'in g = make Bit in g','in other = make Bit in other'),error='code 6)')
    # Keep one use of the independent generic type-changing worker.
    case('Carrier',read('Carrier'),'10 20 30 41')
    free = ordinary.replace('export knowhow Monad[Ordinary] {','').rsplit('}',1)[0].replace('(>>=)','link')
    (work/'Free.cod').write_text(free)
    one = 'using "./Free.cod" { Ordinary, link }\n'+run[run.index('using symbol'):]
    one = one.replace('twice(x,to_number,to_bit)','link(x,to_number)').replace('if (result())','if (result() != 0:UInt64)')
    case('DirectOne',one,error=body)
    raw = free.replace('data Bound','export data Bound').replace(
        '-> action[-> B] with Ordinary throwing X | Y in G','-> ref Bound[A,B,X,Y] in G').replace(
        'const ref pair = make','return make').split('        action result:')[0]+'    }\n'
    (work/'Free.cod').write_text(raw)
    case('ConcreteOne',one,'41')
    case('ConcreteTwo',one.replace('link(x,to_number)','link(link(x,to_number),to_bit)').replace(
        'if (result() != 0:UInt64)','if (result())'),'41')
    case('WithCount',read('Count'),'41')
    case('Reversed',read('Count').replace('data P <: Parsing;\ndata P <: Counted;',
                                        'data P <: Counted;\ndata P <: Parsing;'),'41')


def closed_controls():
    work = module.parents[3]
    # Reproduce design's application edit in the old finite library.
    # This suite alone uses the old Boolean choice and concrete helper list.
    sys.path.insert(0, str(prev.parent))
    from closed import prepare, silent
    for label in ['Traced', 'Quiet']:
        app = prepare(work) if label=='Traced' else silent(work)
        source = app
        relay = work/'Relay.cod'
        lines = relay.read_text().splitlines(True)
        assert len(lines)==18
        shutil.copy(relay, module.parents[4])
        for first in ['gates','tokens']:
            source = source.replace(first+' >>= to_number >>= to_bit','twice('+first+', to_number, to_bit)')
            case(label+first,source,error='code 2)')
        lines[0]=lines[0].replace('Unit,','Unit, ToNumber, ToBit,')
        extra = ''.join(lines[2:]).replace('via','through').replace(
            'k:[bool -> bool] on Unit','k:[bool -> UInt64] on ToNumber').replace(
            'h:[bool -> bool] on Unit','h:[UInt64 -> bool] on ToBit').replace(
            'k:[bool -> bool] with Unit','k:[bool -> UInt64] with ToNumber').replace(
            'h:[bool -> bool] with Unit','h:[UInt64 -> bool] with ToBit')
        relay.write_text(''.join(lines)+extra)
        assert len(relay.read_text().splitlines())==34
        shutil.copy(relay, module.parents[4])
        case(label+'Expanded',source,'10 20 30 10 10 20 20 30 10 10 30 10 20 30 10' if label=='Traced' else '41')


def packets():
    raw = (effects/'papers/examples/BoundPayload.cod').read_text()
    case('NoParser',raw.replace('    effect @parser = local;', ''),error='symbol supply is unproved')
    for name, compiler in [('Installed',installed),('Raw',tool)]:
        case(name,raw,'3 3 2',compiler=compiler)
    stmt = r'action frame = size >>= take \ limit;'
    case('Named',raw.replace(stmt,r'action part = take \ limit; action frame = size >>= part;'),'3 3 2')
    case('BadAmount',raw.replace(stmt,r'action frame = size >>= take \ size;'),error='code 2)')
    case('TwiceBound',parser/'TwiceBound.cod','3 3 2')
    triple = raw.replace('limit:UInt64, n:', 'tag:UInt64, limit:UInt64, n:').replace(
        'ref span =', 'assert tag == 9:UInt64; ref span =').replace('take:[UInt64,','take:[UInt64, UInt64,')
    case('TwoBefore',triple.replace(stmt,r'val tag <- 9:UInt64; action frame = size >>= take \ tag \ limit;'),
         error='generic call instantiation')
    # Verify the raw step independently of guards that observe cursor progress.
    for size,limit,success in [(0,3,True),(2,1,False)]:
        sample = raw.split('    if (!success)')[0]+'''    assert run.session.outcome == (EmptyRESULT:ParseOutcome);
    return run.session.state.offset
}
proc check()'''+raw.split('proc check()')[1].split('    behave @print')[0]
        sample += f'    behave @print(observe(frame, {48+size}:UInt8, {str(success).lower()}))\n}}\ncheck();\n'
        sample = sample.replace('RESULT','Success' if success else 'Failure').replace(
            'limit <- 3:UInt64',f'limit <- {limit}:UInt64')
        case('Raw'+str(size),sample,'1')
    shutil.copy(here.parent/'transfer-manifest/authoring/reject/Reject.cod',work)
    source = (parser/'Packets.cod').read_text()
    case('Packets',source,'1011 1012 1111 103 1031 1032')


def shipping():
    src = effects/'applications/monad'
    expected = (here/'shipping/expected').read_text()
    assert len(expected.splitlines()) == 31
    for name, compiler in [('Original',installed), ('Edited',tool)]:
        app = work/name
        shutil.copytree(src,app)
        path = app/'shipping.cod'
        text = path.read_text()
        if name=='Edited':
            text = text.replace('(<|>)','either').replace('customer <|> supervisor','either(customer, supervisor)')
            assert '<|>' not in text
            path.write_text(text)
        case(name+'Shipment',app/'shipment.cod',expected,compiler=compiler)
        path.write_text(text+'\n'+(here/'shipping/Eligibility.cod').read_text())
        case(name+'Eligibility',path,'51 0 51 52 1 51 52 53 1 51 52 53 0',compiler=compiler)


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work/'out').mkdir()
    current,module = prefix('typed')
    signatures()
    closed_controls()
    current = tool
    packets()
    shipping()
    current,module = prefix('punctuation')
    module.write_text((parser/'Sequence.cod').read_text()+(parser/'Brackets.cod').read_text())
    case('Brackets',parser/'Use.cod','2 0 105 101 102')
    print(len(passed),'sources in three modes')
    if failed or wanted-set(passed):
        sys.exit('unexpected '+str(failed)+' missing '+str(wanted-set(passed)))
