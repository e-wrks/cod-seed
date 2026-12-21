#!/usr/bin/env python3
"""Replay the bounded Parsed delivery on one regular booter."""
from pathlib import Path
from tempfile import TemporaryDirectory

from check import check, edit, moved, read


def declarations(home):
    source = read('Reduced.cod')
    check(home, 'Reduced', source, [])
    check(home, 'Imported', edit(source, 'cap Parsing {}\narray SourceBytes[UInt64]:UInt8',
                                 'using "pcl" { Parsing, SourceBytes }'), [])
    loan = source.split('    return')[0].replace('Parsed[B,R]', 'ref const Tree in R')
    check(home, 'Loan', loan + '    return t\n}\n', [])
    fixed = source.replace('∃[owner set S] ', '').replace('[const owner N within S] ', '')
    fixed = edit(fixed, '[const owner R within S] Parsed[B,R]', 'Parsed[B,N]')
    fixed = edit(fixed, 'const owner G]', 'const owner G, const owner N]')
    check(home, 'Fixed', fixed, [])
    check(home, 'Named', edit(fixed, 'const ref t =', 'const ref t:const Tree in N ='), [])
    formal = fixed.split('    action read')[0] + '    t:const Tree in N)' + fixed.split('with Parsing in G)')[1]
    formal = formal.replace('const owner G, ', '').replace('    const ref t = read()\n', '')
    check(home, 'Formal', formal, [])
    alias = edit(formal, '    t:const Tree', '    tree:const Tree')
    check(home, 'AliasLimit', edit(alias, '    return', '    const ref t = tree\n    return'),
          errors=('lexical record is outside',))

    check(home, 'CrossRoles', edit(source, 'Parsed[B,R]', 'Parsed[R,B]'), errors=(':15:33:', 'lexical record'))
    check(home, 'CrossLabels', edit(source, 'bytes -> source, t -> root', 'bytes -> root, t -> source'),
          errors=(':18:14:', 'code 2'))
    check(home, 'SetAsOwner', edit(source, 'ref const Tree in N', 'ref const Tree in S'),
          errors=(':13:34:', 'name binding'))
    check(home, 'Writable', edit(source, 'root:const Tree', 'root:Tree'), errors=(':15:33:', 'lexical record'))
    check(home, 'UnusedOwner', edit(source, 'Parsed[B,R]', 'Parsed[B,B]'), errors=(':15:33:',))
    double = edit(source, '    val first:', '    const ref other:const Tree in N,\n    val first:')
    double = edit(double, '    return', '    const ref q = read()\n    return')
    check(home, 'TwoOpenings', edit(double, 't -> root,', 't -> root, q -> other,'),
          errors=(':16:33:', 'lexical record'))
    extra = edit(source, 'action read:', 'other:const Tree in B, action read:')
    check(home, 'Unrelated', edit(extra, 't -> root', 'other -> root'), errors=(':18:31:', 'B is a possible owner', 'S is allowed'))
    scratch = edit(source, '∃', 'region Area {}\n∃')
    scratch = edit(scratch, '    return', '''    own region g:Area <- make region {}
    const ref extra = make Tree in g { next = null; first <- 2; past <- 8 }
    return''')
    check(home, 'Escaping', edit(scratch, 't -> root', 'extra -> root'), errors=(':21:31:', 'own region g', 'S is allowed'))


def bounds(home, base):
    src = base + """proc widen(bytes:const SourceBytes in B, slot:Tree in G,
    action a:[-> ref const Tree in X] with Parsing in G,
    action b:[-> ref const Tree in Y] with Parsing in G)
    -> [const owner R within (X,Y)] Parsed[B,R]
    ∀[const owner B, owner G, const owner X, const owner Y] {
    action ab = a <|> b
    return parse(bytes, ab)
}
"""
    check(home, 'Both', src, [])
    check(home, 'Explicit', edit(src, 'parse(bytes, ab)', 'parse(bytes, ab) where [B, G]'), [])
    check(home, 'CallerR', edit(src, 'parse(bytes, ab)', 'parse(bytes, ab) where [B, G, X]'), errors=('code 9',))
    single = edit(src, '[const owner R within (X,Y)] Parsed[B,R]', 'Parsed[B,X]')
    check(home, 'Singleton', edit(single, 'parse(bytes, ab)', 'parse(bytes, a)'), [])
    check(home, 'NoNarrowing', single, errors=('code 5',))
    for keep, missing in ('XY', 'YX'):
        narrow = edit(src, 'within (X,Y)', f'within ({keep})')
        narrow += 'func later() -> UInt64 { return false }\n'
        check(home, 'Only' + keep, narrow,
              errors=(missing + ' is a possible owner', keep + ' is allowed', 'return expects UInt64, got bool'))

    three = edit(src, '    action b:', '    action c:[-> ref const Tree in Z] with Parsing in G,\n    action b:')
    three = edit(three, 'const owner Y]', 'const owner Y, const owner Z]')
    three = edit(three, 'return parse(bytes, ab)', 'action abc = ab <|> c\n    return parse(bytes, abc)')
    check(home, 'Three', edit(three, '(X,Y)', '(X,Y,Z)'), [])
    for owner in 'XYZ':
        kept = ','.join(x for x in 'XYZ' if x != owner)
        check(home, 'Drop' + owner, edit(three, '(X,Y)', f'({kept})'), errors=(owner + ' is a possible owner',))


def exercise(home, src):
    first = [97, 1, 11, 17, 98, 45, 11]
    retry = [97, 2, 11, 21, 98, 49, 11]
    all_runs = (first + retry + [99, 99, 73, 88]) * 2
    check(home, 'Parsed', src, all_runs)
    check(home, 'FixedOuter', src.replace('[const owner R within (G)] Parsed[B,R]', 'Parsed[B,G]'), all_runs)
    check(home, 'CallOrder', edit(src, 'parse(bytes, saved)', 'parse(bytes, saved) where [B, G]'), all_runs)
    check(home, 'ExplicitLoan', edit(src, 'const ref t =', 'const ref t:const Tree in N1 ='), all_runs)
    check(home, 'Reorder', edit(src, 'bytes -> source, t -> root, t.first -> first, t.past -> past',
                                't.first -> first, t -> root, t.past -> past, bytes -> source'), all_runs)
    direct = src[:src.index('    action fresh:')] + src[src.index('    # Cleanup'):]
    direct = edit(direct, 'parse(bytes, saved)', 'parse(bytes, cached)')
    check(home, 'Direct', direct, (first + [99, 99, 99, 73, 88]) * 2)
    fail = edit(src, '        if (self.fail) { load(1:UInt64):void }\n', '')
    fail = edit(fail, '    own region p:', '''    defer { if (fail) { load(1:UInt64):void } }
    own region p:''')
    check(home, 'CancelPrepared', fail, all_runs)
    cancel = edit(src, '    const ref t = read()', '''    const ref t = read()
    defer { load(1:UInt64):void }''')
    check(home, 'CancelParsed', cancel, [73, 88, 73, 88, 99, 99, 73, 88] * 2)
    copy = edit(src, '    return parse(bytes, saved)', '    view kept := parse(bytes, saved)\n    return kept')
    check(home, 'NamedCopy', copy, errors=('required return type',))
    check(home, 'NoReject', edit(src, '    effect Parsing::@reject = () => { behave @print(99); return }\n', ''),
          errors=('Parsing::@reject',))
    check(home, 'WrongOwner', src.replace('[const owner R within (G)] Parsed[B,R]', 'Parsed[B,B]'),
          errors=('code 5',))
    for label, target in [('Tree', 'item.root.past'), ('Source', 'item.source[0]')]:
        check(home, 'Write' + label, edit(src, '        red.past <- 45', f'        {target} <- 45'),
              errors=('writable place',))
    for miss, values in [('false', first), ('true', retry)]:
        case = src.split('    test(width,')[0] + f'''    test(width, {miss}, false, false, false)
}}
cases(32);
cases(64);
'''
        path = home / 'Move.cod'
        path.write_text(case)
        moved(home, path, values * 2)


with TemporaryDirectory() as directory:
    home = Path(directory)
    declarations(home)
    source = read('Parsed.cod')
    assert read('Reduced.cod').split('data Tree')[1] in source
    bounds(home, source.split('array Row')[0])
    exercise(home, source)
