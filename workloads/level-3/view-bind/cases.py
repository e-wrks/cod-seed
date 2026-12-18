"""Materialize complete clients. Both stages read the same source for each comparison."""
from pathlib import Path

here = Path(__file__).resolve().parent
level = here.parent
seed = (here/'Hit.cod').read_text()
prefix, exercise = seed.split('proc exercise')
setup, live = exercise.split('    action x:')
start = 'proc exercise'+setup
actions, _ = ('    action x:'+live).split('    view item')
later = 'func later() -> UInt64 { return (2:Int64) }\n'
work = '''data Work[owner G] <: Ordinary { ref reader:Reader, ref inspector:Inspect }
'''
pair = '''    action x:[-> Hit[G]] with Ordinary in G = self.reader;
    action k:[view const Hit[G] -> UInt64] with Ordinary in G = self.inspector;
    view item := x();
    return k(item)
}
'''
writable = '''    defer {
        self.chosen.past <- 5:UInt64;
        self.chosen = self.following;
        (self.saved <- 7:UInt64):void
    };
'''
failing = '''using "std:exceptions" UnhandledDeferError;
array Words[UInt64]:UInt64
proc interrupt() -> void {
    const ref words = make Words(1:UInt64,0:UInt64);
    words[1:UInt64]:void
}
'''
grow = '    const ref block = make Growth(1048576:UInt64,7:UInt8) in g;\n'
maker = 'make Work in g { reader = reader; inspector = inspector }'
forms = ('Ordinary','Producer','Actions','Pair','Bind')


def one(src, old, new):
    assert src.count(old) == 1, old
    return src.replace(old,new)


def client(form, *, write=False, equal=False, reverse=False, trace=False, fail=False, width=None):
    src = prefix
    setup = start
    init = actions
    read, score = 'x()', 'k'
    if write:
        src = one(src,'(const Reader','(Reader')
        src = one(src,'    return { self',writable+'    return { self')
    if trace or fail:
        src = one(src,'    val tag','    behave @print(20:UInt64);\n    val tag')
        marker = '    behave @print(10:UInt64);\n'
        if fail:
            src = failing+src
            marker += '    defer { behave @print(11:UInt64); interrupt() };\n'
        src = one(src,'    defer {' if write else '    return { self',
                  marker+('    defer {' if write else '    return { self'))
    if form in ('Ordinary','Producer'):
        src = one(src,'proc (const Inspect in G).(())(', 'proc inspect(self:const Inspect in G, ')
        init = actions.splitlines(True)[0]
        score = 'inspect'
        if form == 'Ordinary':
            src = one(src,'proc (','proc produce(self:')
            src = one(src,').(())()',')')
            read = 'produce(reader)'
            init = ''
    if form == 'Pair':
        src += work
        if write:
            src += 'proc invoke(self:Work in G) -> UInt64 ∀[const owner G] {\n'+pair
            init = '    const ref bound = '+maker+';\n'
        else:
            src += 'proc (const Work in G).(())() -> UInt64 ∀[const owner G] {\n'+pair
            init = '    action bound:[-> UInt64] with Ordinary in g = '+maker+';\n'
    if form == 'Bind':
        src = 'using "monad" (>>=);\n'+one(src,'type Ordinary;', 'using "./Ordinary.cod" { Ordinary, Monad };')
        init += '    action bound = x >>= k;\n'
    if width:
        src = 'array Growth[UInt64]:UInt8\n'+src
        setup = one(setup,'make region {}',f'make region(128:UInt64 -> capacity_hint, {width}:UInt64 -> ptr_bits) {{}}')
    if equal:
        setup = one(setup,'8:UInt64','2:UInt64')
    composed = form in ('Bind','Pair')
    def receive(name):
        return '' if composed else f'    view {name} := {read};\n'
    def call(name):
        if composed:
            return 'invoke(bound)' if write and form=='Pair' else 'bound()'
        return score+'('+('inspector,' if score=='inspect' else '')+name+')'
    def show(name):
        return '    behave @print('+call(name)+');\n'
    sep = '' if write else '    reader.chosen = original;\n'
    moving = grow if width else ''
    head = src+setup+init
    if trace or fail:
        head += '    behave @print(1:UInt64);\n'
    if fail:
        body = '''    val pending <- 41:UInt64;
    try {
''' + (('    '+receive('first')) if not composed else '') + '''        (pending <- '''+call('first')+'''):void
    } catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending);
'''
    elif reverse:
        assert not composed
        body = receive('first')+sep+receive('second')+moving+show('second')+show('first')
    else:
        body = receive('first')+moving+show('first')+sep+receive('second')+show('second')
    return head+body+'}\nexercise();\n'


def negatives():
    src = client('Actions')
    duplicate = prefix[prefix.index('view Hit'):prefix.index('data Reader')].replace('Hit','Other')
    for form in ('Actions','Bind'):
        body = client(form)
        mismatch = one(body,'data Reader',duplicate+'data Reader').replace('const Hit[','const Other[')
        yield 'Different'+form,mismatch
    yield 'BadResult',one(one(src,'data Reader',duplicate+'data Reader'),'[-> Hit[g]]','[-> Other[g]]')
    for name,statement in (('Bits','item.saved <- 7:UInt64'),('Target','item.root.past <- 7:UInt64')):
        yield name,one(src,'    val tag',f'    {statement};\n    val tag')
    yield 'Regional',one(src,'data Reader','data Box[owner G] { slot:Hit[G] }\ndata Reader')
    yield 'Slot',one(src,'proc exercise', '''proc escape(view item:const Hit[G]) -> ref const UInt64 in G ∀[const owner G] {
    return item.saved
}
proc exercise''')
    yield 'Access',one(client('Actions',write=True),'ref reader =','ref reader:const Reader in g =')
    yield 'Allocate',one(src,'    return { self','    const ref extra = make Tree in G { past <- 9:UInt64 };\n    return { self')
    yield 'DifferentOwner',one(one(src,'    action x:', '    own region e:Arena <- make region {};\n    action x:'),'[-> Hit[g]]','[-> Hit[e]]')
    yield 'WrongInputOwner',one(one(src,'    action x:', '    own region e:Arena <- make region {};\n    action x:'),'[view const Hit[g]','[view const Hit[e]')


def adapted():
    """Isolated trial edits. Keep the value interface in a separate client root."""
    monad = (level/'native-action-bind/native/Monad.cod').read_text().replace('where [','∀[')
    ordinary = (level/'generic-action-architecture/native/Ordinary.cod').read_text().replace('where [','∀[')
    return monad.replace('[A -> B]', '[view const A -> B]'),ordinary.replace('[A -> B]', '[view const A -> B]')


def schedule(src,values):
    bits,chosen,following,a,b = values
    trees = ('original','spare')
    src = one(src,'past <- 2:UInt64',f'past <- {a}:UInt64')
    src = one(src,'spare = make Tree in g { past <- 8:UInt64',f'spare = make Tree in g {{ past <- {b}:UInt64')
    return one(src,'saved <- 1:UInt64; chosen = spare; following = original',
               f'saved <- {bits}:UInt64; chosen = {trees[chosen]}; following = {trees[following]}')


def checked(src):
    src = src.replace('region Arena', '''using "std:exceptions" Exception;
data Unavailable <: Exception { n:UInt64 }
region Arena''')
    src = src.replace('-> Hit[G] ∀', '-> Hit[G] throwing Unavailable ∀').replace(
        'Hit[g]] with Ordinary in g','Hit[g]] with Ordinary throwing Unavailable in g')
    src = src.replace('    return { self.saved','''    defer { behave @print(11:UInt64) };
    if (self.saved == 1:UInt64) { throw Unavailable { n <- 77:UInt64 } };
    return { self.saved''')
    return src.split('    behave @print(bound());')[0]+'''    val pending <- 41:UInt64;
    try { (pending <- bound()):void }
    catch (bad:const Unavailable) { behave @print(bad.n) };
    behave @print(pending)
}
exercise();
'''


def dual(reverse):
    first = client('Bind')
    second = client('Bind',write=True)
    # Same tree type and imported implementation. Both fresh lexical results
    # have the same layout, but the actions name different nominal views.
    other = second[second.index('view Hit'):second.index('\nexercise();')]
    other = other.replace('Hit','Other').replace('Reader','Writer').replace('Inspect','Sum').replace('exercise','again')
    calls = 'again();\nexercise();' if reverse else 'exercise();\nagain();'
    return one(first,'\nexercise();','\n'+other+'\n'+calls)
