"""Small edits of the original shared-bind CoD callers. No replacement bind or choice."""
from subprocess import run
from profiles import clients, edit, shared

optional_x = '''proc optionalX() -> void {
    optional(() => {{ expect_chunk(@live.run,@live.bytes,@live.issue,"x"):void }},@live.run,@live.issue):void
}
'''
hint = '    assert continue_with(() => {{ optionalX() }},@live.run,@live.issue);'
letter = '    if (!expect_chunk(@live.run,@live.bytes,@live.issue,"a")) { behave @reject() };'
digit = letter.replace('"a"', '"r"')
pure = '''data Pure <: Parsing { bit:bool }
const proc Pure.(())() -> bool { return self.bit }
'''


def single(src, call='result,97,114,false'):
    return src.split(clients.driver)[0] + '    trial(' + call + ')\n}\nexercise();\n'


def independent(stale=True, explicit=False):
    src = single(clients.reader, 'changed,114,0,false')
    src = edit(src, 'data Letter', pure+'data Letter')
    src = edit(src, 'make Letter in g { bit <- true }', 'make Pure in g { bit <- false }')
    src = edit(src, 'twice(flag,', 'twice(want_b,')
    if stale:
        src = edit(src, '    during(', '    expect_chunk(p.session,input,p.issue,"x"):void;\n    during(')
    if explicit:
        src = edit(src, 'return self.bit', 'succeed(@live.run); return self.bit')
    return src


def optional(src, where):
    src = edit(src, 'fresh_run, ', 'fresh_run, optional, ')
    src = edit(src, 'proc letter(', optional_x+'proc letter(')
    return edit(src, where, where+'\n'+hint)


def last(src, kind):
    src = optional(src, digit)
    if kind == 'pure':
        return edit(src, 'return testNumber(n)', 'return n != 0')
    if kind == 'printed':
        return edit(src, '    succeed(@live.run);\n    return n != 0', '    return n != 0')
    assert kind == 'explicit'
    return src


def middle(consumed, live):
    # No preceding choice can add a hint. Observe the failed suffix directly.
    src = single(clients.suffix(), 'entire,97,0,false')
    src = edit(src, 'twice(flag,', 'twice(want_a,')
    src = edit(src, 'return readNumber(v,self.n)', 'return self.n')
    if live:
        src = optional(src, letter)
    if not consumed:
        src = edit(src, letter, '    succeed(@live.run);')
    return src


def extended(wrapper):
    if wrapper:
        src = clients.schedule(clients.reader, wrapper=True).split('    trial(changed,')[0]
        call = 'changed,fallback,true,'
    else:
        src = clients.suffix().split(clients.driver)[0]
        call = 'result,'
    src = last(src, 'pure')
    src = edit(src, 'b:UInt8,empty:bool)', 'b:UInt8,c:UInt8,empty:bool)')
    src = edit(src, 'if (b == 0) { 1:UInt64 } else { 2:UInt64 }',
               'if (c != 0) { 3:UInt64 } else { if (b == 0) { 1:UInt64 } else { 2:UInt64 } }')
    src = edit(src, '    view ctx', '    if (c != 0) { (input[2:UInt64] <- c):void };\n    view ctx')
    for rewind in ([False,True] if wrapper else [False]):
        for text in ('ar','br','arx','brx','ary','bry','ab','r'):
            args = call + (str(rewind).lower()+',' if wrapper else '')
            codes = ','.join(str(ord(char)) for char in text.ljust(3,'\0'))
            src += f'    trial({args}{codes},false);\n'
    return src + '}\nexercise();\n'


def examples():
    yield 'First', independent()
    yield 'Clean', independent(False)
    yield 'Marked', independent(explicit=True)
    for kind in ('explicit','printed','pure'):
        yield kind.title(), last(single(clients.suffix()), kind)
    for consumed in (0,1):
        for live in (0,1):
            yield f'Middle{consumed}{live}', middle(consumed,live)
    yield 'Suffix', extended(False)
    yield 'Wrapper', extended(True)
    yield 'Faults', run(['patch','-s','--fuzz=0','-o','-',shared/'Reader.cod',shared/'faults.diff'],
                        capture_output=True,text=True,check=True).stdout
