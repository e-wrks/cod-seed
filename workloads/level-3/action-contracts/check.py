"""Run the private compiler against CoD inputs only. Keep profile failures visible."""
import shutil
import subprocess as sp
import sys
import tempfile
from pathlib import Path
from commitment import program
from closed import prepare, prior, silent

here = Path(__file__).resolve().parent
native = here / 'native'
tool = Path(sys.argv[1]).resolve()
wanted = set(sys.argv[2:])
ran = set()
failed = []
wrong = 'operand checking failed (code 2)'
limit = 'outside the supported compiler profile'


def source(name):
    return (native/(name+'.cod')).read_text()


def case(label, body, trace='', error='', blame=''):
    if wanted and label not in wanted:
        return
    ran.add(label)
    (w/(label+'.cod')).write_text(body)
    for mode in ['--check-declarations', '--emit-c-provider', '--run']:
        result = sp.run([compiler, mode, label+'.cod'] + (['.'] if mode == '--emit-c-provider' else []),
                        cwd=w, capture_output=True, text=True)
        if error:
            ok = result.returncode in [1, 2, 6, 8] and error in result.stderr and blame in result.stderr
        else:
            ok = not result.returncode and result.stdout.split() == (trace.split() if mode == '--run' else [])
        if not ok:
            print(label, mode, result.returncode, result.stderr[:290], result.stdout[:150], flush=True)
            failed.append(label)
            return
    print(label, error or trace or 'ok', flush=True)


def signatures():
    for name in ['Price','Tray']:
        case(name, source(name), error='source read failed (code 20)')
    case('Monad', source('Monad'), error=limit)
    case('Head', source('Parser'), error=limit)
    case('Tiny','export knowhow Run[M] { export proc go(action r:[-> bool] in G) -> bool where [const owner G] }',
         error='action signatures and receiver call methods')
    case('Implementation', '''type Reading;
export knowhow Run[Reading] with (@input_rule) {
    export proc go() -> bool { return true }
}''', error='source read failed (code 30)')
    module.write_text(source('Monad'))
    case('Twice', source('Twice'), error=limit)
    case('Generic', '''export proc keep(action r:[-> bool] with M in G)
    -> action[-> bool] with M in G where [M, const owner G] { return r }''', error='name binding failed')
    case('LocalHead', source('Promise'), error='code 5)')
    case('Commit', program(), '100201 100300 100201 100201301 100201300')


def storage():
    shutil.copy(native/'PolicyTypes.cod', w)
    local = source('Local')
    case('Separate', local, '41')
    case('Reverse', local.replace('data P <: Parsing;', '').replace('data Q <: Parsing;', 'data Q <: Parsing; data P <: Parsing;'), '41')
    case('OldFrom', local.replace('with Parsing in g', 'with Parsing from (@print) in g'), error='source read failed')
    case('BadLocal', local.replace('with Parsing in g','with Predicate in g'), error=wrong)
    case('SilentFunc',local.replace('const proc','const func'),'41')
    case('Applied',local.replace('with Parsing','with Parser[Parsing]'),error='source read failed')
    case('Short',local.replace('a:[-> bool] with Parsing in g','a with Parsing'),error='source read failed')
    body = source('Delivery')
    case('Written',body,'41')
    changed = body.replace('    const ref slot', '''    action saved = a;
    a = b;
    assert a();
    assert !saved();
    a = saved;
    const ref slot''')
    case('Rebind',changed,'41')
    start, rest = body.split('data Slot')
    start = start.replace('proc supply','export proc supply')
    client = '''using symbol "std:io" @print
using "./Producer.cod" supply as get
using "./PolicyTypes.cod" Parsing
data Slot''' + rest.replace('supply(', 'get(')
    for clause in [True, False]:
        label = 'Explicit' if clause else 'Inferred'
        provider = start if clause else start.replace(' with Parsing','')
        (w/'Producer.cod').write_text(provider)
        case(label,client,'41')
        mixed = provider.replace('Q[owner G] <: Parsing','Q[owner G] <: Predicate')
        case(label+'Mixed',mixed,error=wrong)
        case(label+'Reverse',mixed.replace('Q[owner G] <: Predicate','Q[owner G] <: Parsing').replace(
             'P[owner G] <: Parsing','P[owner G] <: Predicate'),error=wrong)
    case('Move',source('Move'),'41 41')
    if 'Move' in ran and 'Move' not in failed:
        sp.run([compiler,'Move.cod','client.o'],cwd=w,check=True)
        sp.run([compiler.with_name('clang'),'client.o','-Wl,--wrap=mremap',
                here.parent/'fixity-expressions/observe_move.c',w/'lib/libcod-runtime.a','-o','observe'],
               cwd=w,check=True)
        output = sp.check_output([w/'observe'],text=True)
        assert output == 'result region moved\n41\n'*2, output
        print(output.strip())
    case('BadSlot',body.replace('rule:[-> bool] with Parsing','rule:[-> bool] with Predicate'),error=wrong)
    case('WrongOwner',body.replace('    slot.rule = changed;', '''    own region other:Grammar <- make region {};
    const ref tag = make UInt64 in other { 20:UInt64 };
    action foreign = supply(true, tag);
    slot.rule = foreign;'''),error='code 6)')
    # Make each wrong replacement independently well-typed up to its assignment.
    other = start.replace('supply','different').replace('Parsing','Predicate')
    (w/'Other.cod').write_text(other.replace('{ Predicate, Predicate }','Predicate'))
    bad = 'using "./Other.cod" different\n'+client.split('    slot.rule =')[0]+'''    action foreign = different(false, mark);
    INSERT
    return 41:UInt64
}
'''
    for name,line in [('Unread','slot.rule = foreign;'),('Unused','a = foreign;')]:
        case(name,bad.replace('INSERT',line),error=wrong)


def actions():
    trace = '10 20 30 10 10 20 20 30 10 10 30 10 20 30 10'
    case('Silent',silent(w),'41')
    case('Direct',prepare(w,direct=True),error='code 5)',blame='Relay.cod:6:')
    case('ReverseMethods',prepare(w,reverse=True),trace)
    app = prepare(w)
    case('Full',app,trace)
    case('Adapters',(prior/'Adapt.cod').read_text(),'10 20 10')
    for first,second in [('Gate','Reading'),('Reading','Gate')]:
        dual = (prior/'Dual.cod.in').read_text().replace('FIRST',first).replace('SECOND',second)
        case('Unused'+first,dual.split('    action pair =')[0]+'}\ninspect();',error=wrong)
        separate = dual.replace('data Dual <: '+first+' {','data Dual {').replace(
            'data Dual <: '+second+';', 'data Dual <: '+first+'; data Dual <: '+second+';')
        case('Dual'+first,separate,error=wrong)
    for label,line in [('Mixed','a <|> p'), ('Flip','p <|> a'), ('Different','integer <|> a'),
                       ('NoInteger','gates >>= to_number; action lost = bad <|> bad')]:
        case(label,app.split('    action read_zero')[0]+'    action bad = '+line+'\n}\ncompare();',error=wrong)


with tempfile.TemporaryDirectory() as temp:
    w = Path(temp)
    (w/'bin').mkdir()
    compiler = w/'bin/cod-booter'
    shutil.copy(tool, compiler)
    compiler.with_name('clang').symlink_to(tool.with_name('clang'))
    lib = tool.parent.parent/'lib'
    module = w/'lib/cod/monad/__modu__.cod'
    module.parent.mkdir(parents=True)
    for f in lib.glob('*.a'):
        (w/'lib'/f.name).symlink_to(f)
    for f in (lib/'cod').iterdir():
        if f.name != 'monad':
            (w/'lib/cod'/f.name).symlink_to(f)
    signatures()
    import grouping
    grouping.trials(w,case)
    import world
    world.compare()
    world.environment(w,case)
    world.ranking(w,case)
    storage()
    actions()
    if failed or wanted-ran:
        sys.exit('unexpected '+str(failed)+', unknown '+str(wanted-ran))
    print(len(ran),'programs in three modes')
