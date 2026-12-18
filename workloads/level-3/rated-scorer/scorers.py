"""The two literal programs, plus the one-line private list spelling."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'report-pair'))
from cases import bp, one, later, report, shared, renamed, answer
from verify import modes, verify, argument

base, final = (bp.work/name/'build/bin/cod-booter' for name in ('base','final'))
installed = (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter')
literal = (here/'Rated.cod').read_text()
ordinary = (here/'Ordinary.cod').read_text()
members = 'cap Rated { using @print, using @adjust }'
declaration = 'cap Rated with (@print,@adjust);'
rated = one(literal,members,declaration)
marker = '    behave @print(19:UInt64);\n'
first = '    behave @print(score(first));\n'
last = '    behave @print(score(second))\n'
seven = '    effect @adjust <- 7:UInt64;\n'
thirteen = '    effect @adjust <- 13:UInt64;\n'
three = '    effect @adjust <- 3:UInt64;\n'
receipt = '    action score:[view const Parsed[S,N] -> UInt64 ∀[const owner S, const owner N]] with Rated in g = scorer;\n'
missing = 'this scalar symbol supply is unproved'
outside = 'the receiver requires a symbol outside the declared cap'
wrong_return = 'operand checking failed (code 10)'


def quiet(src):
    return one(one(src,marker,''),'return @adjust + self.bias','return self.bias')


def mark(values):
    return ' '.join('19 '+v for v in values.split())


def drop(src):
    return one(one(src,thirteen,''),three,'')


def restore(src):
    return one(src,three,'    behave @print(@adjust);\n')


def startup(src):
    return str(len(src.splitlines()))+':1', missing


def schedule(src,action):
    suffix = '5621 5820' if action else '5521 5720'
    a = '5226 5519 '+suffix
    b = '5226 5519 '+('5631 5820' if action else '5531 5720')
    c = '5226 5525 '+('5621 5816' if action else '5521 5716')
    yield 'Exact',src,mark(a)
    yield 'NoThree',one(src,three,''),mark(b)
    yield 'NoSeven',one(src,seven,''),mark(c)
    yield 'Restored',restore(src),mark(b).replace('5519 ','5519 13 ')
    absent = one(src,thirteen,'')
    yield 'NoThirteen',absent,startup(absent)


def direct(src):
    text = src[:src.index('proc report(')]+src[src.index('proc exercise('):]
    for left,right in [('a','b'),('b','a')]:
        text = one(text,f'report(score,{left},{right})',
                   f'{{{{ behave @print(score({left})); effect @adjust <- 7:UInt64; behave @print(score({right})) }}}}')
    return text


def narrow(src,policy):
    return one(src,declaration,'cap Rated with (@'+policy+');')


def ambient(src):
    return one(one(src,thirteen,''),receipt,thirteen+receipt)


def cold(src):
    return src[:src.index(receipt)+len(receipt)]+'    assert true\n}\nexercise();\n'


def no_calls(src):
    return one(one(src,first,''),seven+last,'    assert true\n')


def local_supplies(src):
    return one(drop(src),first,'    effect @adjust <- 11:UInt64;\n'+first)


def expired(src):
    return one(src,thirteen,'    {{\n'+thirteen+'    }};\n')


def distinct(src,local_side):
    other = declaration.replace('Rated','Other')
    src = one(src,declaration,declaration+'\n'+other)
    use = 'with Rated in '+('g' if local_side else 'G')
    return one(src,use,use.replace('Rated','Other'))


def live_cases():
    plain = quiet(rated)
    yield 'Plain',plain,answer
    yield 'Both',local_supplies(rated),mark('5224 5519 5629 5820')
    yield 'BothSilent',local_supplies(plain),answer
    yield 'Unused',cold(rated),''
    yield 'NoCalls',no_calls(drop(rated)),''
    yield 'NoCallsSilent',no_calls(drop(plain)),''
    yield 'OnlySecond',one(drop(rated),first,''),mark('5519 5820')
    yield 'OnlySecondQuiet',one(drop(plain),first,''),'5512 5813'
    yield 'Shared',shared(rated),mark('5226 5519 5621 5820')
    yield 'Renamed',renamed(rated),mark('5226 5519 5621 5820')
    yield 'ReverseDeclaration',one(rated,'(@print,@adjust)','(@adjust,@print)'),mark('5226 5519 5621 5820')
    yield 'Direct',direct(rated),mark('5226 5519 5621 5820')


def variations():
    from cases import reverse, explicit
    values = mark('5226 5519 5621 5820')
    yield 'ByRole', explicit(rated,'B -> N,A -> S','D -> N,C -> S'),values
    yield 'Positional',explicit(rated),values
    yield 'Reversed',reverse(rated),mark('5525 5220 5816 5625')
    split = one(one(rated,'52:UInt8) in t;', '52:UInt8) in s;'),'make Tree in t','make Tree in n')
    yield 'Split',split,values
    yield 'Ambient',ambient(rated),values
    yield 'Observer',one(rated,'return @adjust + self.bias','return self.bias'),mark(answer)
    # An installation inside the receiver itself covers its read at admission.
    covered = one(narrow(drop(rated),'print'),marker,thirteen+marker)
    yield 'SelfSupplied',one(covered,seven,''),mark('5226 5525 5631 5826')
    yield 'Internal',one(drop(rated),first,thirteen+first),mark('5226 5519 5631 5820')
    yield 'SecondScope',one(drop(rated),first,'    {{\n'+thirteen+first+'    }};\n'),mark('5226 5519 5631 5820')
    yield 'ScopeRestored',one(restore(rated),'    report(score,b,a)','    report(score,b,a);\n    behave @print(@adjust)'),mark('5226 5519')+' 13 '+mark('5631 5820')+' 13'
    silent = one(quiet(rated),first,'    score(first):void;\n')
    yield 'NoOutput', one(silent,last, '    score(second):void\n'),''
    yield 'Neither',one(one(quiet(rated),declaration,'cap Rated;'),thirteen,''),answer
    yield 'Alias',one(rated,'@print;','@print as @marker;').replace('(@print,@adjust)','(@marker,@adjust)').replace(
        'behave @print','behave @marker'),values
