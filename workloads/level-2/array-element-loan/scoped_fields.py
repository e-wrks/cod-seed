"""A scoped handler borrows each saved field's slot and actual controller."""
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

from check import verify_cases
from regional_pointers import ABSENT, VIEW, field_source

STEP = 'proc symbol @step() -> UInt64;'
CALL = 'behave @print(behave @step())'


def handler(value):
    return 'effect proc @step() -> UInt64 { return '+value+' };'


def clients(kind, width, native):
    text = field_source(kind, width, native).replace('proc demo()', STEP+'\nproc demo()')
    start = text[:text.index('    ref field =')]
    grow = text[text.index('    const ref more'):text.index('    behave @print(field')]
    tail = text[text.index('    behave @print(rows[1].tag'):]
    slot = f'    ptr opt:{kind} in r = rows[1].item;\n'
    clear = '    (opt = null):void\n'
    saved = '    const ref field = rows[1].item\n    '+handler('field:UInt64')+'\n'
    direct = start+saved+grow+'    '+CALL+'\n'+tail

    def match(body, scope=False):
        arm = f'        ref seen:{kind} in r -> '
        body = ('{{ '+body+' }}') if scope else ('{ '+body+' }')
        return '    case opt of {\n        null -> { behave @print(91:UInt64) }\n'+arm+body+'\n    }\n'

    setup = handler('seen:UInt64')+' '
    present = match(setup+CALL)
    yield 'Saved', direct, VIEW
    yield 'Present', start+slot+grow+present+tail, VIEW
    yield 'Absent', start+slot+clear+grow+present+tail, ABSENT
    yield 'Clear', start+slot+grow+match(setup+clear+CALL)+tail, VIEW
    # Move after installing the handler and clearing the original pointer.
    yield 'Inside', start+slot+match(setup+clear+grow+CALL, True)+tail, VIEW
    if kind != 'UInt32':
        return
    filled = f'    ptr opt:{kind} in r = null\n    ptr next:{kind} in r = rows[1].item\n    opt = next;\n'
    yield 'Filled', start+filled+grow+present+tail, VIEW
    yield 'Live', direct.replace('const ref field', 'ref field').replace(
        '    '+CALL, '    '+CALL+'\n    field = rows[2].item;\n    '+CALL), '59 41 7 59 19 41'
    yield 'Transfer', direct.replace('own region r:', 'own region first:').replace(
        '    ref rows', '    own region r:Store <- first;\n    ref rows'), VIEW
    second_width = 64 if width == 32 else 32
    other = f'''    own region s:Store <- make region({second_width} -> ptr_bits) {{}}
    ref other = make Commands(3, make Cell {{ tag <- 7:UInt8; item <- 13:UInt32; tail <- 19:UInt8 }}) in s
    const ref second = other[2].item
'''
    yield 'Mixed', direct.replace('    ref rows', other+'    ref rows').replace(
        'return field:UInt64', 'return field:UInt64 + second:UInt64'), '72 7 59 19 41'
    yield 'Shared', direct.replace('    const ref field', '    const ref second = rows[2].item\n    const ref field').replace(
        'return field:UInt64', 'return field:UInt64 + second:UInt64'), '100 7 59 19 41'


def cases():
    for width in (32, 64):
        for native, layout in [(False, 'CoD'), (True, 'C')]:
            for kind in ('UInt8', 'UInt32', 'UInt64'):
                for tag, text, trace in clients(kind, width, native):
                    name = layout+kind+'In'+str(width)+tag
                    yield name, text, trace, 1
                    if kind == 'UInt32':
                        yield name+'Small', text.replace('1048576', '2').replace('1048575', '1'), trace, 0


def refusals():
    for native, layout in [(False, 'CoD'), (True, 'C')]:
        for tag, text, _ in clients('UInt32', 32, native):
            if tag not in ('Saved', 'Present'):
                continue
            name = 'field' if tag == 'Saved' else 'seen'
            source = text.replace('ptr opt:UInt32', 'ptr opt:const UInt32').replace(
                'ref seen:UInt32', 'ref seen:const UInt32').replace(
                'const ref field =', 'const ref field:const UInt32 in r =')
            write = '('+name+' <- 73:UInt32):void'
            yield layout+tag+'ReadOnly', source.replace('return '+name, write+'; return '+name), write


def supplier_reads():
    # Read the same expression in the supplier. The nested case scope in
    # Inside is outside the trusted translator's admitted procedure forms.
    for name, text, expected, moves in cases():
        if 'Inside' in name:
            continue
        value = text.split('effect proc @step() -> UInt64 { return ', 1)[1].split(' };', 1)[0]
        source = text.replace(STEP+'\n', '').replace(handler(value), '')
        yield name, source.replace(CALL, 'behave @print('+value+')'), expected, moves


def seed_limits(driver):
    # Report the trusted translator's current refusal separately from linked execution.
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home / '.cod/packages').mkdir(parents=True)
        source = home / '__main__.cod'
        for name, text, _, _ in cases():
            source.write_text(text)
            r = run([driver, '--translate', source, '--emit-bc', 'app.bc'], cwd=tmp,
                    text=True, capture_output=True, timeout=20)
            assert r.returncode == 2 and 'seed translation limit:' in r.stderr, (name, r)
            assert not (home / 'app.bc').exists()
            print(name, r.stderr.split('__main__.cod:')[-1].strip())


if __name__ == '__main__':
    for path in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        driver = Path(path).resolve()
        if driver.name == 'cod-seed':
            verify_cases(driver, supplier_reads(), [])
            seed_limits(driver)
        else:
            verify_cases(driver, cases(), refusals())
