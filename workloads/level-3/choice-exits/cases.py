"""Compile independent edits of Mixed.cod. Keep complete callers in the replay directory."""
from pathlib import Path

here = Path(__file__).resolve().parent
old = here.parent / 'action-invocation-and-dispatch'
mixed = (here / 'Mixed.cod').read_text()
prefix = mixed[:mixed.index('proc requireX')]
later = '\nproc later() -> UInt64 { throw Syntax { n <- 88:UInt64 } }\n'
syntax = '    catch (bad:const Syntax) { return bad.n + 100:UInt64 }\n'
build = '    catch (fail:const Build) { return fail.n + 200:UInt64 }\n'


def edit(src, start, end, replacement):
    first = src.index(start)
    return src[:first] + replacement + src[src.index(end, first):]


def fragment(name):
    return (here / (name + '.inc')).read_text()


def matrix():
    src = edit(mixed, 'proc runFirst', 'proc apply', fragment('Matrix') + '\n')
    return (src.replace('mode == 1 || mode == 2', 'result >= 100')
            .replace('last:[-> UInt64] with Parsing in g', 'last:[-> UInt64] with Parsing throwing Syntax in g')
            .replace('make Last in g { n <- 0:UInt64', 'make Last in g { n <- 51:UInt64')
            .replace('.. 9:UInt64', '.. 125:UInt64'))


def labelled(inner):
    helpers = fragment('Label')
    src = mixed.replace('        trial(left,i);\n        trial(right,i)',
                        '        if (i != 1 && i != 2) { trial(right,i) }')
    src = edit(src, '    action pair:', '    action inner', '')
    if inner:
        src = edit(src, '    action second:', '    behave @print(9:', '''    action sub:[-> UInt64] with Parsing in g = make Delegating in g { n <- 43:UInt64 };
    action right = first <|> sub;
''')
    else:
        helpers = helpers.split('data Delegating')[0]
        src = src.replace('result <- apply(selected)', 'result <- silent(selected)')
    return src.replace('proc trial(', helpers + 'proc trial(')


def relay(name, handled, propagated):
    body = mixed[mixed.index('proc apply'):mixed.index('proc trial')]
    inner = (body.replace('proc apply', 'proc invoke').replace(propagated, '')
             .replace('-> UInt64 ∀', '-> UInt64 throws ' + name + ' ∀'))
    outer = body.replace(handled, '').replace('return selected()', 'return invoke(selected)')
    return mixed.replace(body, inner + outer)


def cleanup_failure():
    src = (mixed.replace('exceptions" Exception;', 'exceptions" { Exception, UnhandledDeferError };')
           .replace('defer { behave @print(35:UInt64) }', 'defer { behave @print(35:UInt64); assert @live.mode == 1 }')
           .replace('    during(() => {{ (result <- apply(selected)):void }},p.session,p.issue);',
                    """    try { during(() => {{ (result <- apply(selected)):void }},p.session,p.issue) }
    catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };"""))
    src = edit(src, '    if (mode == 1 || mode == 2)', 'proc exercise()', '    assert result == 41\n}\n')
    return src.replace('trial(left,i);\n        trial(right,i)', 'if (i == 0 || i == 7) { trial(left,i); trial(right,i) }')


def probes():
    two = (old / 'limits/TwoErrors.cod').read_text()
    for x in 'ab':
        for y in 'ab':
            yield x + y, two.replace('a <|> b', x + ' <|> ' + y)
    mini = (old / 'invocation/Mini.cod').read_text().replace('where [', '∀[')
    yield 'Mini', mini
    yield 'Unary', mini.replace('    return a(c)', '    action bad = a <|> a;\n    return a(c)')
    yield 'Mixed', mixed
    cold = edit(mixed, 'proc apply', 'proc exercise()', '')
    yield 'Cold', cold.split('    for (i in')[0] + '}\nexercise();\n'
    yield 'Fault', cleanup_failure()
    yield 'Inferred', mixed.replace('pair:[-> UInt64] with Parsing throwing Syntax | Build in g', 'pair')
    yield 'ReverseSet', mixed.replace('Syntax | Build', 'Build | Syntax')
    yield 'ReverseCatch', mixed.replace(syntax + build, build + syntax)
    yield 'NestedCatch', mixed.replace('    try { return selected() }\n' + syntax,
                                        '    try {\n        try { return selected() }\n    ' + syntax + '    }\n')
    yield 'DeclareSyntax', relay('Syntax', build, syntax)
    yield 'DeclareBuild', relay('Build', syntax, build)
    yield 'Matrix', matrix()
    yield 'Flag', prefix + fragment('Flag')
    pending = prefix.replace('exceptions" Exception', 'exceptions" { Exception, UnhandledDeferError }') + fragment('Pending')
    yield 'Pending', pending
    yield 'Captured', edit(pending, '    return retry(', '    defer { finish()', '').replace(
        'merge(session,saved)', 'merge(@live.run,saved)')
    inner = labelled(True)
    yield 'Inner', inner
    adapted = inner.replace('return silent(inner)', 'return apply(inner)')
    yield 'Adapted', adapted
    yield 'AdaptedWhole', adapted.replace('during(() => {{ (result <- apply(selected))',
                                         'during(() => {{ (result <- silent(selected))')
    yield 'Whole', labelled(False)
    yield 'Recovery', edit(mixed.replace('label, attempt', 'with_recovery, label, attempt'),
                           '    continue_with(() => {{\n        expect_chunk', 'proc exercise()', fragment('Recovery'))
    yield 'Reentry', (mixed.replace('exceptions" Exception;', 'exceptions" { Exception, AssertionFailedError };')
                      .replace('    requireX();', '    if (@live.mode == 9) { again() };\n    requireX();')
                      .replace('proc exercise()', fragment('Reentry') + 'proc exercise()')
                      .replace('0:UInt64 .. 9:UInt64', '9:UInt64 .. 10:UInt64'))
    for name, handler in [('Build', build), ('Syntax', syntax)]:
        yield 'Missing' + name, mixed.replace(handler, '') + later
        yield 'Narrow' + name, mixed.replace('pair:[-> UInt64] with Parsing throwing Syntax | Build',
                                            'pair:[-> UInt64] with Parsing throwing ' + name)
        yield 'Second' + name, mixed.replace('action left =', 'action left:[-> UInt64] with Parsing throwing ' + name + ' in g =')
        for arm in ('left', 'right'):
            # Check the inferred composite directly, without an annotated formal.
            invocation = f'    try {{ {arm}():void }} catch (err:const {name}) {{}}\n'
            yield 'Only' + name + arm, mixed.split('    behave @print(9:')[0] + invocation + '}\nexercise();\n' + later
    yield 'NoSupply', mixed.replace('    effect @live = ctx;', '')
    field = (here / 'Field.cod').read_text()
    yield 'Field', field
    yield 'FieldDirect', field.replace('delegate(self.child)', 'self.child()')
    yield 'Inline', mixed.replace('    try { return selected() }', '''    val answer <- 41:UInt64;
    try {
        label(() => {{ (answer <- selected()):void }},@live.run,@live.issue,"");
        return answer
    }''')
