"""Complete callers for the fixed-width private comparison."""
from pathlib import Path
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bind-passability'))
import clients as bp
from clients import one

bind=(here/'WidthBind.cod').read_text()
promote=(here/'WidthPromote.cod').read_text()
trace=(here/'WidthTrace.cod').read_text()
legacy=bind.replace('{ Ordinary, Monad, (>>=) }','(>>=)').replace(' with Ordinary in g',' in g')
exact='    action exact = single >>= small;'
wider='    action wider = single >>= large;'
batch='    action batch = full >>= large;'
bad='    action bad = full >>= small;'
plans='\n'.join([exact,wider,batch])
calls='''    behave @print(exact());
    behave @print(wider());
    behave @print(batch())'''
idle='    behave @print(7:UInt64)'
direct=one(one(legacy,'using "monad" (>>=)\n',''),plans+'\n'+calls,'''    val a <- single();
    behave @print(small(a));
    behave @print(large(a));
    behave @print(large(full()))''')
participants=('Source','Batch','Small','Large')
relations=''.join(f'data {name} <: Ordinary;\n' for name in participants)


def upper(text):
    return one(text,'41:UInt8','255:UInt8')


def high(text):
    return one(text,'300:UInt64','4294967297:UInt64')


def only(text,plan):
    return one(one(text,plans,plan),calls,calls.splitlines()[plans.splitlines().index(plan)].rstrip(';'))


def reject(text,after):
    valid=one(one(text,calls,idle),'300:UInt64','41:UInt64')
    return one(valid,plans,'\n'.join([plans,bad] if after else [bad,plans]))


def loop(text):
    return one(text,calls,'''    for (n in 0:UInt64 .. 256:UInt64) {
        seed.n <- n:UInt8;
        behave @print(exact());
        behave @print(wider())
    };
    behave @print(batch())''')


def repeat(text):
    return one(text,calls,trace[trace.index('    behave @print(1:UInt64);'):trace.index('\n}\ndemo')])


def advance(text):
    return one(text,calls,'''    behave @print(batch());
    behave @print(wider());
    behave @print(exact());
    seed.n <- 255:UInt8;
    shipment.n <- 4294967297:UInt64;
    behave @print(exact());
    behave @print(wider());
    behave @print(batch());
    seed.n <- 0:UInt8;
    behave @print(wider());
    behave @print(exact())''')


def ordering(text,order):
    lines=plans.splitlines()
    return one(text,plans,'\n'.join(lines[i] for i in order))


def same(text):
    return one(text,'return n + 100:UInt64','return n + 1:UInt64')


def retype(text):
    return one(text,'large:[UInt64','large:[UInt8')


def observing(text):
    # These calls are confined to instrumented clients, outside the provider.
    text=one(text,'region Shop','proc "C" mark(n:UInt64) -> UInt64;\nregion Shop')
    text=one(text,'{ return self.n }\ndata Batch','''{
    defer { mark(11:UInt64):void };
    mark(10:UInt64):void;
    return self.n
}
data Batch''')
    text=one(text,'{ return self.n }','{ mark(12:UInt64):void; return self.n }')
    text=one(text,'{ return (n:UInt64)','{ mark(21:UInt64):void; return (n:UInt64)')
    text=one(text,'{ return n + 100','{ mark(20:UInt64):void; return n + 100')
    return one(text,plans,plans+'\n    mark(1:UInt64):void;')


issue=(here/'Widen.cod').read_text()
altered=one(issue,'return n + 1:UInt64','return n + 100:UInt64')
too_big=issue.replace('n:UInt8 }','n:UInt64 }').replace('() -> UInt8','() -> UInt64').replace(
    '41:UInt8','41:UInt64').replace('x:[-> UInt8]','x:[-> UInt64]')
outputs='42 141 400'
maximum='256 355 400'
visits='1 10 11 42 10 11 20 355 20 4294967397 10 11 20 101'
advance_answer='400 141 42 256 355 4294967397 100 1'
loop_answer=' '.join([str(n+inc) for n in range(256) for inc in (1,100)]+['400'])


def explicit(text):
    convert='''data Promote {}
const proc Promote.(())(n:UInt8) -> UInt64 { return n:UInt64 }
data Promote <: Ordinary;
'''
    return one(one(text,'proc demo()',convert+'proc demo()'),wider,'''    const ref convert = make Promote in g {};
    action up:[UInt8 -> UInt64] with Ordinary in g = convert;
    action wider = (single >>= up) >>= large;''')


def marker_failure(text):
    failure=bp.load('Failure')
    text=one(text,'region Shop',failure[failure.index('using "std:exceptions"'):failure.index('region Arena')]+'region Shop')
    text=one(text,'defer { mark(11:UInt64):void }','defer { mark(11:UInt64):void; interrupt() }')
    return one(text,calls,'''    val pending <- 41:UInt64;
    try { (pending <- wider()):void }
    catch (bad:const UnhandledDeferError) { behave @print(91:UInt64) };
    behave @print(pending)''')

# Keep every participant declaration and call intact. Establish
# their relations in the client, independently of the concrete data bodies.
client=one(bind,'proc demo()',relations+'proc demo()')


def facade(name,profile,files=bp.spec):
    tool=bp.stage(name,profile,files)
    lib=tool.parents[1]/'lib/cod/monad'
    (lib/'Core.cod').write_text(files[0])
    (lib/'Provider.cod').write_text(one(files[1],'"monad"','"./Core.cod"'))
    (lib/'__modu__.cod').write_text('export import "./Core.cod" (>>=)\nexport import "./Provider.cod" { Ordinary, Monad }\n')
    return tool


def as_val(text):
    return text.replace('.(())(n:UInt','.(())(val n:UInt').replace(':[UInt',':[val UInt')


def numeric_result(text,kind):
    return text.replace('n:UInt8','n:'+kind).replace('41:UInt8','41:'+kind).replace(
        '-> UInt8','-> '+kind).replace('[UInt8 ->','['+kind+' ->')


def applied(text):
    # Keep the concrete participant untouched, but exercise the imported
    # two-step helper with a shared actual for the two Large arguments.
    return 'using "./Relay.cod" twice;\n'+one(one(text,plans,
        '    action scale = twice(single,large,large);'),calls,'    behave @print(scale())')

first_bind='    action narrow = x >>= f;'
second_bind='    action wide = x >>= k;'
two_prints='    behave @print(narrow());\n    behave @print(wide())'
earlier='using "monad" (>>=)\n'+issue[:issue.index('    val a <-')]+first_bind+'\n'+second_bind+'\n'+two_prints+'\n}\ndemo();\n'
converted=earlier.replace('Large.(())(n:UInt64) -> UInt64 { return n +',
                          'Large.(())(n:UInt8) -> UInt64 { return (n:UInt64) +').replace('k:[UInt64','k:[UInt8')
