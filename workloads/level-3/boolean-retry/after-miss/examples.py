"""Edits to the pinned native clients. The same programs run on both sides."""
from pathlib import Path
from subprocess import run

here = Path(__file__).resolve().parent
shared = here.parent.parent / 'shared-bind'
choice = here.parent.parent / 'choice-exits'
common = (here.parent / 'Common.cod').read_text()
reader = (shared / 'Reader.cod').read_text()
expected = (choice / 'Mixed.cod').read_text().split('proc expected(')[1].split('proc requireX')[0]
observe = '''    behave @print((run.session.outcome:UInt8):UInt64);
    behave @print(run.session.state.offset)'''
suffix = '''
    continue_with(() => {{
        expect_chunk(@tokens.run,@tokens.bytes,@tokens.issue,"z"):void
    }},run.session,run.issue):void;
    expected(run.issue)'''


def edit(text, before, after):
    assert text.count(before) == 1, before
    return text.replace(before, after)


def scalar(expression, bit=False, follow=False, stale=False):
    text = edit(common, 'action retried = x <|> y;', 'action retried = ' + expression + ';')
    if bit:
        text = edit(text, 'bit <- false', 'bit <- true')
    if stale:
        text = edit(text, '    succeed(run.session);',
                    '    expect_chunk(run.session,text,run.issue,"x"):void;')
        text = edit(text, '    assert run.session.outcome == (EmptySuccess:ParseOutcome);', observe + ';')
    if follow:
        text = edit(text, 'SourceBytes, expect_chunk', 'SourceBytes, ExpectedItem, continue_with, expect_chunk')
        text = edit(text, 'proc compare()', 'proc expected(' + expected + 'proc compare()')
    return edit(text, '    assert run.session.outcome == (ConsumedSuccess:ParseOutcome) && run.session.state.offset == 1',
                observe + (';' + suffix if follow else ''))


pure = '''data Pure <: Parsing { bit:bool }
const proc Pure.(())() -> bool { return self.bit }
data Letter'''


def guarded(bit=False, expression='want_a <|> want_b', spelling='r'):
    text = edit(reader, 'data Letter', pure)
    text = edit(text, 'make Letter in g { bit <- true }', 'make Pure in g { bit <- ' + str(bit).lower() + ' }')
    text = edit(text, 'action flag = want_a <|> want_b;', 'action flag = ' + expression + ';')
    return text.split('    trial(result,')[0] + f'    trial(result,{ord(spelling[0])},{ord(spelling[1]) if len(spelling)>1 else 0},false)\n}}\nexercise();\n'


def checked():
    # The middle reader throws after the pure child delivers, before consuming r.
    src = run(['patch', '-s', '--fuzz=0', '-o', '-', shared/'Reader.cod', shared/'faults.diff'],
              text=True, capture_output=True, check=True).stdout
    src = edit(src, 'data Letter', pure)
    src = edit(src, 'with Parsing throwing Intro in g = make Letter in g { bit <- true }',
               'with Parsing in g = make Pure in g { bit <- false }')
    src = edit(src, 'if (@live.run.state.offset == 1)', 'if (@live.run.state.offset == 0)')
    return src.split('    trial(result,')[0] + '    trial(result,114,0,false)\n}\nexercise();\n'


def prefix(mode):
    call = 'during(() => {{ behave @print(if (retried()) { 1:UInt64 } else { 0:UInt64 }) }},run.session,run.issue);'
    step = 'assert expect_chunk(run.session,text,run.issue,"y");\n    '
    src = scalar('x <|> p', follow=True)
    if mode == 'independent':
        return edit(src, call, step + call)
    if mode == 'inline':
        return edit(src, call, step + '''during(() => {{
        continue_with(() => {{ behave @print(if (retried()) { 1:UInt64 } else { 0:UInt64 }) }},
                      @tokens.run,@tokens.issue):void
    }},run.session,run.issue);''')
    helper = '''proc consume(action rule:[-> bool] with Parsing in G) -> void ∀[const owner G] {
    val result <- true;
    continue_with(() => {{ (result <- rule()):void }},@tokens.run,@tokens.issue):void;
    behave @print(if (result) { 1:UInt64 } else { 0:UInt64 })
}
'''
    src = edit(src, 'proc compare()', helper + 'proc compare()')
    return edit(src, call, step + 'during(() => {{ consume(retried) }},run.session,run.issue);')


def examples():
    yield 'Saved', scalar('x <|> parsed')
    yield 'Direct', scalar('x <|> p')
    yield 'Left', scalar('x <|> p <|> y', follow=True)
    yield 'Right', scalar('x <|> (p <|> y)', follow=True)
    yield 'TrueBit', scalar('x <|> p <|> y', bit=True, follow=True)
    yield 'Stale', scalar('p <|> y', stale=True)
    yield 'Reject', scalar('x <|> x', follow=True)
    yield 'Consumed', scalar('y <|> parsed', follow=True)
    yield 'Original', scalar('x <|> y', follow=True)
    yield 'Independent', prefix('independent')
    yield 'Sequence', prefix('sequence')
    yield 'Inline', prefix('inline')
    yield 'Read', guarded()
    yield 'Number', guarded(True)
    yield 'Nested', guarded(expression='want_a <|> (want_b <|> want_a)')
    yield 'Commit', guarded(spelling='ab')
    yield 'Both', guarded(spelling='ar')
    yield 'Skip', guarded(spelling='b')
    yield 'Real', reader.split('    trial(result,')[0] + '    trial(result,114,0,false)\n}\nexercise();\n'
    yield 'Stop', checked()
