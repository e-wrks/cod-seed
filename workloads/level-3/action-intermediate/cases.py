"""Independent client edits for the closed, same-owner comparison."""
from pathlib import Path

here = Path(__file__).resolve().parent
level = here.parent
forward = (here/'Forward.cod').read_text()
factor = '    effect @factor <- 10:UInt64;\n'
pick = 'action pick:[-> action[-> UInt64] with Pricing in g] with Ordinary in g = picker;'
bind = '    action bound = pick >>= k;'
later = 'func later() -> UInt64 { return (2:Int64) }\n'


def one(text, before, after):
    assert text.count(before)==1, before
    return text.replace(before, after)


def receive(body):
    code = one(forward, '-> action[-> UInt64] with Pricing in G ∀', '-> UInt64 ∀')
    code = one(code,'in g -> action[-> UInt64] with Pricing in g]', 'in g -> UInt64]')
    code = one(code,'    return f\n', '    '+body+'\n')
    return one(code,'    action saved = bound();\n'+factor+'    behave @print(saved());','    behave @print(bound());')


def simple(src):
    return one(src,'using "./Ordinary.cod" { Ordinary, Monad }','type Ordinary;')


def live(width=64):
    code = one(forward,'region Arena', 'array Growth[UInt64]:UInt8\nregion Arena')
    code = one(code, 'make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
    return one(code, factor+'''    behave @print(saved());''','''    const ref second = make Scale in g { n <- 37:UInt64 };
    action other:[-> UInt64] with Pricing in g = second;
    const ref source = make Pick in g { f = other };
    picker.f = source.f;
    action fresh = bound();
    const ref block = make Growth(1048576:UInt64,7:UInt8) in g;
    (r.n <- 119:UInt64):void;
    effect @factor <- 2:UInt64;
    behave @print(saved());
    behave @print(fresh());
    behave @print(saved());''')


def probes():
    yield 'Forward',forward
    yield 'Lost',one(forward,factor,'')
    yield 'Moved',live()
    yield 'Drop',receive('return 7:UInt64')
    yield 'Local',receive('effect @factor <- 10:UInt64; return f()')
    yield 'Need',receive('return f()')
    yield 'NoCall',forward.split(factor)[0]+'}\ndemo();\n'
    yield 'Erase',one(forward,'action saved = bound()', 'action saved:[-> UInt64] with Ordinary in g = bound()')
    yield 'Wrong',forward.replace('action f:[-> UInt64] with Pricing in G)', 'action f:[-> UInt64] with Ordinary in G)').replace('action k:[action[-> UInt64] with Pricing','action k:[action[-> UInt64] with Ordinary')
    yield 'NoHead',one(forward,'type Pricing;', 'cap Pricing with (@factor);')


def installed():
    code = (here/'Picker.cod').read_text()
    yield 'Discard',code
    yield 'Outer',one(code,'    behave @print(bound())',factor+'    behave @print(bound())')
    yield 'Idle',one(code,'    behave @print(bound())','')
    yield 'Direct',code.split('    action bound')[0]+'''    action k:[action[-> UInt64] from (@factor) in g -> UInt64] in g = receiver;
    behave @print(k(x))
}
demo();
'''
    join = one(code,'picker >>= receiver','join(picker)')
    yield 'Join',one(join,'    behave @print(bound())',factor+'    behave @print(bound())')
    yield 'JoinIdle',one(join,'    behave @print(bound())','')
    yield 'JoinMissing',join


def active():
    src = (level.parent/'level-2/callback-transfers/Active.cod').read_text()
    yield 'Active',src
    handler = '    effect @reject = () => { return 99:UInt64 };\n'
    src = one(one(src,handler,''),'    return go()\n}\nbehave', handler+'    return go()\n}\nbehave')
    yield 'Late',src
    keep = '''proc keep(action x:[-> UInt64] from (@reject) in G)
    -> action[-> UInt64] from (@reject) in G where [const owner G] {
    return x
}
'''
    tail = src.index('    behave @print(attempt')
    saved = one(src[:tail],'proc test()',keep+'proc test()')+'    action saved = keep(keep(go));\n'+src[tail:].replace('go','saved')
    yield 'Saved',saved
    yield 'Missing',one(saved,handler,'')
    yield 'Skip',one(saved,handler+'    return saved()', '    return 7:UInt64')
    yield 'Erased',one(saved,'-> action[-> UInt64] from (@reject) in G','-> action[-> UInt64] in G')


def migrate(text):
    # These pinned controls have only declaration clauses.
    return text.replace('where [','∀[').replace(' from (@factor)','').replace(' from (@reject)','')


def recompose():
    text = one(forward,'proc demo()', '''data Step <: Pricing {}
const proc Step.(())(n:UInt64) -> UInt64 { return n + 1:UInt64 }
proc demo()''')
    return one(text,'    behave @print(saved());','''    const ref step = make Step in g {};
    action after:[UInt64 -> UInt64] with Pricing in g = step;
    action twice = saved >>= after;
    behave @print(twice());''')


def immediate():
    text = one(receive('return 7:UInt64'),'proc demo()', '''proc selected(action source:[-> UInt64] with Pricing in G) -> action[-> UInt64] with Pricing in G ∀[const owner G] {
    behave @print(5:UInt64);
    return source
}
proc demo()''')
    return one(one(text,'f = x','f = selected(x)'), '    behave @print(bound());','    behave @print(bound());\n    behave @print(bound());')


def failure(when):
    src = forward if when == 'saved' else receive('return 7:UInt64')
    src = '''using "std:exceptions" Exception;
data Failure <: Exception { n:UInt64 }
'''+src
    if when == 'pick':
        src = one(src,'Pricing in G\n    ∀','Pricing in G throwing Failure\n    ∀')
        src = one(src,'in g] with Ordinary in g = picker;', 'in g] with Ordinary throwing Failure in g = picker;')
        return one(src,'    return self.f','''    defer { behave @print(11:UInt64) };
    if (true) { throw Failure { n <- 77:UInt64 } };
    return self.f''')
    if when in ('inner','saved'):
        src = one(src,'-> UInt64 {','-> UInt64 throwing Failure {')
        src = one(src,'    return self.n','''    defer { behave @print(31:UInt64) };
    if (self.n == 115:UInt64) { throw Failure { n <- 77:UInt64 } };
    return self.n''').replace('] with Pricing in','] with Pricing throwing Failure in')
        if when == 'saved':
            return src
    src = one(src,'-> UInt64 ∀','-> UInt64 throwing Failure ∀')
    src = one(src,'UInt64] with Ordinary in g = receiver;', 'UInt64] with Ordinary throwing Failure in g = receiver;')
    return one(src,'    return 7:UInt64','''    defer { behave @print(21:UInt64) };
    if (self.marker == 20:UInt64) { throw Failure { n <- 77:UInt64 } };
    return 7:UInt64''' if when == 'drop' else '    effect @factor <- 10:UInt64; return f()')


def catch(src, target):
    return one(src,f'    behave @print({target}());',f'''    val pending <- 41:UInt64;
    try {{ (pending <- {target}()):void }}
    catch (bad:const Failure) {{ behave @print(bad.n) }};
    behave @print(pending);''')


def transports():
    return receive('effect @factor <- 10:UInt64; return f()').replace('proc demo()', '''data Independent <: Ordinary {}
const proc Independent.(())(action f:[-> UInt64] with Pricing in G) -> UInt64 ∀[const owner G] {
    effect @factor <- 2:UInt64;
    return f()
}
proc demo()''').replace('    behave @print(bound());','''    const ref extra = make Independent in g {};
    action call:[action[-> UInt64] with Pricing in g -> UInt64] with Ordinary in g = extra;
    action other = pick >>= call;
    behave @print(bound());
    behave @print(other());''')


def construction_supply():
    text = one(forward, 'proc demo()', '''proc selected(action origin:[-> UInt64] with Pricing in G) -> action[-> UInt64] with Pricing in G ∀[const owner G] {
    effect @factor <- 10:UInt64;
    return origin
}
proc demo()''')
    return one(one(text,'f = x','f = selected(x)'),factor+'    behave @print(saved());','    behave @print(saved());')
