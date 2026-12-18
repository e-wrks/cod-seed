"""Keep the two #77 inputs and the report-pair program unchanged on disk."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
level = here.parent
sys.path.insert(0,str(level/'report-pair'))
from cases import bp, one, later, report, captured, local, answer
import verify
from verify import modes

base = bp.work/'base/build/bin/cod-booter'
final = bp.work/'final/build/bin/cod-booter'
installed = (bp.root/'build/bin/cod-booter', bp.root/'build/checked/bin/cod-booter')
sample = (here/'Check.cod').read_text()
output = '    behave @print(19:UInt64);\n'
silent = one(sample,output,'')
caller = one(silent,'    assert answer',output+'    assert answer')
cleanup = one(sample,output,'    defer { behave @print(19:UInt64) };\n')
renamed = one(sample,'@print\n','@print as @show\n').replace('behave @print','behave @show')
helper = 'proc notify() -> void { behave @print(19:UInt64) }\n'
printing = 'proc notify(n:UInt64) -> void { behave @print(n) }\n'
empty = 'proc notify() -> void {}\n'
call = '    notify();\n'
site = 'const proc Check'
wider = 'cap Output with (@print);'
members = 'cap Output { using @print }'
stamp = (here/'Stamp.cod').read_text()


def idle(src):
    return one(src,'    val answer <- read();\n    assert answer == 41','    assert true')


def ceiling(src,decl=wider):
    return one(src,'cap Ordinary;',decl).replace('with Ordinary in','with Output in')


def notify(defs):
    return one(one(sample,output,call),site,defs+site)


def historical(src,method=False,action=False):
    text = one(src,'cap Ordinary;\n','')
    if method:
        text = one(text,'-> UInt64 {','-> UInt64 from (@print) {')
    return one(text,' with Ordinary',' from (@print)' if action else '')


def reduced():
    return dict(Receiver=sample, Caller=caller, Deferred=cleanup, Alias=renamed, Helper=notify(helper),
                First=notify(printing+empty), Last=notify(empty+printing),
                Unrelated=notify(empty+printing.replace('notify','other')))


def charge(src):
    return one(src,'using "pcl"', '''using "./Stamp.cod" proc @stamp;
symbol from "./Stamp.cod" @rate;
using "pcl"''')


rate = '    effect @rate <- 13:UInt64;\n'
activate = '    effect proc @stamp;\n'
second = '    effect @rate <- 7:UInt64;\n'


def near(src,where,text):
    return one(src,where,text+where)


def stamped():
    text = charge(report)
    first = '    action score:[view const Parsed[S,N] -> UInt64 ∀[const owner S, const owner N]] with Ordinary in g'
    outer = near(near(text,first,rate+activate),'    report(score,b,a)',second)
    billed = outer.replace('score(first))','score(first) + (behave @stamp()))').replace(
        'score(second))','score(second) + (behave @stamp()))')
    inner = '    return (behave @stamp()) + self.bias'
    inside = one(outer,'    return self.bias',inner)
    own = one(text,'    return self.bias',rate+activate+inner)
    return dict(Charged=billed, NoCapture=one(billed,rate,''), Absent=one(billed,activate,''),
                Expired=one(billed,rate+activate,rate).replace('    report(score,a,b);','    {{\n'+activate+'    report(score,a,b)\n    }};'),
                Inside=inside, Unused=inside.split('    own region s:')[0]+'    assert true\n}\nexercise();\n',
                Local=own, StampOutput=billed)


def prepare(tool,label,text):
    path = bp.prepare(tool,label,text)
    if '"./Stamp.cod"' in text:
        content = stamp
        if label=='StampOutput':
            content = 'using symbol "std:io" @print\n'+one(content,'return @rate','behave @print(@rate); return @rate')
        (path.parent/'Stamp.cod').write_text(content)
    if '"./Helper.cod"' in text:
        method = helper if label.startswith('Niladic') else printing
        (path.parent/'Helper.cod').write_text('using symbol "std:io" @print\nexport '+method)
    return path


verify.prepare = prepare
