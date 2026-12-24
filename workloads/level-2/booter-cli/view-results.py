"""CoD v0.8.3 lexical record results and owner arguments."""
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

components = runpy.run_path(str(Path(__file__).with_name('view-components.py')))
HEAD = components['HEAD']
TYPE = 'view Cursor { val marker:UInt64, val offset:UInt64 }\n'
FACTORY = 'func cursor(n:UInt64) -> Cursor { return { n -> offset, 7:UInt64 -> marker } }\n'
WRAP = 'func relay(n:UInt64) -> Cursor { return cursor(n) }\n'
DEMO = '''proc demo() -> void {
    view one:Cursor := cursor(17:UInt64)
    view two := relay(41:UInt64)
    behave @print(one.offset)
    behave @print(two.offset)
}
demo();
'''
ERROR = 'using "std:exceptions" IndexOutOfBoundsError\n'
THROW = 'throw IndexOutOfBoundsError(1:UInt64, 0:UInt64)'
MARK = 'proc mark(n:UInt64) -> UInt64 { behave @print(n); return n }\n'
CATCH = '''proc demo() -> void {
    try {
        view it:Cursor := cursor(41:UInt64)
        behave @print(it.marker)
        behave @print(it.offset)
    } catch (e:const IndexOutOfBoundsError) { behave @print(81:UInt64) }
}
demo();
'''


def selected(route, shape):
    if route == 'Beside':
        return {}, shape, 'Cursor'
    files = {'Types.cod': HEAD + 'export ' + shape}
    relay = 'using "./Types.cod" Cursor;\nexport Cursor;\n'
    use = 'using "./Types.cod" Cursor;\n'
    if route == 'Alias':
        files['Relay.cod'] = relay.replace('Cursor;', 'Cursor as Start;', 1).replace('export Cursor', 'export Start')
        return files, 'using "./Relay.cod" Start as Position;\n', 'Position'
    if route == 'Relay':
        files['Relay.cod'] = relay
        use = 'using "./Relay.cod" Cursor;\n'
    return files, use, 'Cursor'


def results(route):
    files, use, target = selected(route, TYPE)
    entry = HEAD + use
    factory = FACTORY.replace('Cursor', target)
    call = (WRAP + DEMO).replace('Cursor', target)
    yield 'Fresh', files, entry + factory + call, '17 41', ''
    yield 'Grouped', files, entry + factory + call.replace(':= cursor(17:UInt64)', ':= (cursor(17:UInt64))'), '17 41', ''
    yield 'ForwardGroup', files, entry + factory + call.replace('return cursor(n)', 'return (cursor(n))'), '17 41', ''
    yielded = entry + ERROR + 'func cursor(n:UInt64) -> ' + target + ' { ' + THROW + ' }\n'
    yield 'ThrowOnly', files, yielded + CATCH.replace('Cursor', target), '81', ''
    yield 'Unused', files, entry + factory + 'behave @print(91:UInt64);\n', '91', ''
    if route != 'Beside':
        source = entry + 'using "./Maker.cod" cursor;\n' + call
        forward = entry + 'using "./Types.cod" cursor;\nexport ' + WRAP.replace('Cursor', target)
        combined = {**files, 'Types.cod': files['Types.cod'] + 'export ' + FACTORY, 'Maker.cod': forward}
        yield 'MakerRelay', combined, entry + 'using "./Types.cod" cursor;\nusing "./Maker.cod" relay;\n' + DEMO.replace('Cursor', target), '17 41', ''
        yield 'Maker', {**files, 'Maker.cod': entry + 'export ' + factory}, source, '17 41', ''
        yield 'Receive', {**files, 'Types.cod': files['Types.cod'] + 'export ' + FACTORY}, \
            entry + 'using "./Types.cod" cursor;\n' + call, '17 41', ''
        other = {**files, 'Other.cod': HEAD + 'export ' + TYPE}
        wrong = entry + 'using "./Other.cod" Cursor as Twin;\n' + factory
        yield 'Wrong', other, wrong + call.replace('one:' + target, 'one:Twin'), None, 'code 2'
        yield 'WrongReturn', other, wrong + call.replace('-> ' + target, '-> Twin', 1), None, 'code 10'
    for name, labels, issue in [
        ('Unknown', 'n -> missing, n -> marker', 'no result component'),
        ('Duplicate', 'n -> offset, n -> offset', 'more than once'),
        ('Missing', 'n -> offset', 'missing'),
        ('WrongBits', 'true -> offset, n -> marker', 'code 2'),
    ]:
        bad = factory.replace('n -> offset, 7:UInt64 -> marker', labels)
        yield name, files, entry + bad + call, None, issue
    yield 'Copy', files, entry + 'func copy(view it:const ' + target + ') -> ' + target + ' { return it }\n' + \
        'behave @print(91:UInt64);\n', None, 'code 10'
    marked = MARK + 'proc cursor(n:UInt64) -> ' + target + ' {\n'
    protected = 'try { return { mark(n) -> offset, mark(7:UInt64) -> marker } } finally { behave @print(73:UInt64)'
    for name, finish, trace in [
        ('Normal', '', '41 7 73 7 41'),
        ('Throw', '; ' + THROW, '41 7 73 81'),
        ('Replace', '; return { mark(59:UInt64) -> offset, mark(8:UInt64) -> marker }', '41 7 73 59 8 8 59'),
    ]:
        source = entry + ERROR + marked + protected + finish + ' }\n}\n' + CATCH.replace('Cursor', target)
        yield name, files, source, trace, ''
    fail = 'proc fail(n:UInt64) -> UInt64 { behave @print(n); ' + THROW + ' }\n'
    body = 'defer { behave @print(73:UInt64) }; return { fail(n) -> offset, mark(7:UInt64) -> marker }\n}\n'
    yield 'FailedInput', files, entry + ERROR + fail + marked + body + CATCH.replace('Cursor', target), '41 73 81', ''


TREE = 'using "./Data.cod" Tree;\n'
REGIONS = '''region Store { ref item:Tree, ref other:Tree }
proc demo() -> UInt64 {
    own region g:Store <- make region {
        item = make Tree { next = null; atom <- 41:UInt64 }
        other = make Tree { next = null; atom <- 59:UInt64 }
    }
    own region h:Store <- make region {
        item = make Tree { next = null; atom <- 17:UInt64 }
        other = make Tree { next = null; atom <- 73:UInt64 }
    }
'''
END = '''    return g.other.atom
}
behave @print(demo());
'''


def loans(route):
    data = HEAD + 'export data Tree { ptr next:Tree, atom:UInt64 }\n'
    for kind in ['One', 'Repeated', 'Independent', 'Second']:
        parameter = 'owner L, owner P' if kind in ('Repeated', 'Independent') else 'owner P'
        source = 'val offset:UInt64' if kind == 'Second' else 'const ref source:const Tree in ' + ('L' if ',' in parameter else 'P')
        shape = 'view Cursor[' + parameter + '] { ' + source + ', const ref dest:Tree in P }\n'
        types, use, target = selected(route, shape)
        distinct = kind in ('Independent', 'Second')
        first_role = 'L' if distinct else 'P'
        roles = 'const owner L, owner P' if distinct else 'owner P'
        args = {'Independent': '[L,P]', 'Repeated': '[P,P]'}.get(kind, '[P]')
        left = 'a.atom -> offset' if kind == 'Second' else 'a -> source'
        make = 'func cursor(a:const Tree in ' + first_role + ', ref b:Tree in P) -> Cursor' + args + \
            ' forall[' + roles + '] { return { b -> dest, ' + left + ' } }\n'
        other = ', other:const Tree in P' if kind == 'Second' else ''
        read = 'proc read(view it:Cursor' + args + other + ') -> void forall[' + \
            ('const owner L, owner P' if kind == 'Independent' else 'owner P') + '] { it.dest.atom <- ' + \
            ('it.offset' if kind == 'Second' else 'it.source.atom') + ' }\n'
        files = {**types, 'Data.cod': data}
        entry = HEAD + TREE + use
        if route == 'Beside':
            entry += make
        else:
            files['Types.cod'] = HEAD + TREE + 'export ' + shape + 'export ' + make
            entry += 'using "./Types.cod" cursor;\n'
        x = 'h.item' if distinct else 'g.item'
        actual = 'it, g.item' if other else 'it'
        output = '17' if distinct else '41'
        invoke = '    view it := cursor(' + x + ', g.other)\n    read(' + actual + ')\n'
        reverse = invoke.replace(x + ', g.other', 'g.other -> b, ' + x + ' -> a')
        consumer = entry + read.replace('Cursor', target)
        yield kind, files, consumer + REGIONS + invoke + END, output, ''
        yield kind + 'Reverse', files, consumer + REGIONS + reverse + END, output, ''
        if route != 'Beside':
            split = {**types, 'Data.cod': data, 'Types.cod': HEAD + TREE + 'export ' + shape}
            local = HEAD + TREE + use + make.replace('Cursor', target) + read.replace('Cursor', target)
            yield kind + 'Labelled', split, local + REGIONS + reverse + END, output, ''
            exported = {**files, 'Types.cod': files['Types.cod'] + 'export ' + read}
            yield kind + 'Public', exported, entry + 'using "./Types.cod" read;\n' + REGIONS + reverse + END, output, ''
            if kind == 'Second':
                public = entry + 'using "./Types.cod" read;\n' + REGIONS
                yield kind + 'PublicConflict', exported, public + reverse.replace('it, g.item', 'it, h.item') + END, None, 'code 6'
        if kind == 'Second':
            for label, run in [('First', invoke), ('Reverse', reverse)]:
                yield kind + label + 'Conflict', files, consumer + REGIONS + run.replace('it, g.item', 'it, h.item') + END, None, 'code 6'
        elif kind == 'Independent':
            same = read.replace('[L,P]', '[P,P]').replace('const owner L, ', '').replace('Cursor', target)
            yield kind + 'Conflict', files, entry + same + REGIONS + invoke + END, None, 'code 6'
        else:
            yield kind + 'Conflict', files, consumer + REGIONS + reverse.replace('g.item', 'h.item') + END, None, 'code 6'
            yield kind + 'Readonly', files, consumer.replace('it.dest.atom <-', 'it.source.atom <-') + REGIONS + invoke + END, None, 'code 7'
        if kind == 'One':
            yield 'OneNoCall', files, consumer + 'behave @print(91:UInt64);\n', '91', ''
            yield 'OneNoRead', files, entry + REGIONS + invoke.replace('    read(it)\n', '') + END, '59', ''
            wrapper = 'func wrap(a:const Tree in P, ref b:Tree in P) -> ' + target + \
                '[P] forall[owner P] { return cursor(a,b) }\n'
            yield kind + 'Wrap', files, consumer + wrapper + REGIONS + invoke.replace(':= cursor', ':= wrap') + END, output, ''


def text_roles():
    source = HEAD + '''using "std:text-storage" utf8_size
view Cursor[owner O] { const ref source:const String in O, val offset:UInt64 }
func cursor(text:const String in O) -> Cursor[O] forall[const owner O] {
    return { 0:UInt64 -> offset, text -> source }
}
func wrap(text:const String in O) -> Cursor[O] forall[const owner O] { return cursor(text) }
func size(left:const String in L, right:const String in R) -> UInt64 forall[const owner L, const owner R] {
    view one:Cursor[L] := wrap(left)
    return utf8_size(one.source)
}
behave @print(size("a", "ab"));
'''
    yield 'Text', {}, source, '1', ''
    yield 'TextWrong', {}, source.replace('one:Cursor[L]', 'one:Cursor[R]'), None, 'code 5'


def readonly(route):
    shape = 'view Cursor[owner O] { const ref source:const Tree in O }\n'
    files, use, target = selected(route, shape)
    factory = 'func cursor(a:const Tree in O) -> Cursor[O] forall[const owner O] { return { a -> source } }\n'
    files['Data.cod'] = HEAD + 'export data Tree { ptr next:Tree, atom:UInt64 }\n'
    entry = HEAD + TREE + use
    if route == 'Beside':
        entry += factory
    else:
        files['Types.cod'] = HEAD + TREE + 'export ' + shape + 'export ' + factory
        entry += 'using "./Types.cod" cursor;\n'
    reader = '''func read(view it:const Cursor[O]) -> UInt64 forall[const owner O] { return it.source.atom }
func use(a:const Tree in O) -> UInt64 forall[const owner O] {
    view it:Cursor[O] := cursor(a)
    return read(it)
}
'''
    source = entry + reader.replace('Cursor', target) + REGIONS + '    return use(h.item)\n}\nbehave @print(demo());\n'
    yield 'ReadOnly', files, source, '17', ''
    wrapper = 'func wrap(a:const Tree in O) -> ' + target + '[O] forall[const owner O] { return cursor(a) }\n'
    wrapped = source.replace('func use(', wrapper + 'func use(').replace(':= cursor(a)', ':= wrap(a)')
    yield 'ReadOnlyWrap', files, wrapped, '17', ''
    yield 'ReadOnlyWrite', files, source.replace('return it.source.atom', 'it.source.atom <- 1:UInt64; return it.source.atom'), None, 'code 7'
    conflict = wrapped.replace('use(a:const Tree in O)', 'use(a:const Tree in O, b:const Tree in B)') \
        .replace('O] {\n    view it:', 'O, const owner B] {\n    view it:') \
        .replace('[O] := wrap', '[B] := wrap').replace('use(h.item)', 'use(h.item, g.item)')
    yield 'ReadOnlyWrong', files, conflict, None, 'code 5'
    yield 'OmittedOwner', files, source.replace('it:' + target + '[O]', 'it:' + target), None, 'type arguments'


def clients():
    yield from text_roles()
    for route in ['Beside', 'Types', 'Relay', 'Alias']:
        for label, files, source, expected, issue in (*results(route), *loans(route), *readonly(route)):
            yield route + label, files, source, expected, issue


if __name__ == '__main__':
    driver = Path(sys.argv[1]).resolve()
    for label, files, source, expected, issue in clients():
        # The trusted translator stops at the Tree loan. Text exercises
        # its owner-bearing wrapper. Run all valid scalar views there too.
        if driver.name == 'cod-seed' and (expected is None or 'Data.cod' in files):
            continue
        with TemporaryDirectory() as tmp:
            home = Path(tmp)
            (home/'.cod/packages').mkdir(parents=True)
            for filename, code in {**files, '__main__.cod':source}.items():
                (home/filename).write_text(code)
            components['check'](driver, home, label, expected, issue)
            print(label, expected if expected is not None else 'refused')
