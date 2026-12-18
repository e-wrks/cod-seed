"""Distinguish a missing permission, a different nominal cap and an uncovered call."""
from quotes import (bp, one, verify, later, modes, final, quote, output, check, cap, unit,
                    five, first, middle, last, trace, other, covered, quiet, include, idle,
                    account, sources, outside, startup)
from prior import ordinary_cases, using, symbols

unknown = 'name binding failed (code 1)'
wrong = 'operand checking failed (code 2)'
result = 'operand checking failed (code 10)'


def controls():
    yield from sources()
    yield 'NamesUsing',using(quote),trace
    yield 'NamesFrom',symbols(quote),trace
    yield 'Before',covered(quote),trace
    yield 'After',one(quote,unit,five+unit),trace
    yield 'Semi',one(quote,cap,cap+';'),trace
    yield 'Output',output,'19'
    yield 'OutputCold',one(output,'    val answer <- read();\n    assert answer == 41','    assert true'),''
    yield 'SilentOther',quiet(other(quote)),'41 41 41'
    yield 'Variable','val cap <- 19:UInt64;\nassert cap == 19;\n',''
    yield 'Function','func cap(n:UInt64) -> UInt64 { return n }\nassert cap(41:UInt64) == 41;\n',''
    for name,src,want in ordinary_cases():
        yield 'Ordinary'+name,src,want


def admissions():
    distinct = other(quote)
    for name,text,at in (
        ('AfterBinding',one(distinct,unit,five+unit),'15:5'),
        ('NoCalls',idle(distinct),'15:5'),
        ('RepeatedOther',covered(include('charge','out','print','charge',src=distinct)),'17:5'),
        ('TwoEarlier',covered(distinct),'17:5'),
        ('TwoEarlierIdle',idle(covered(distinct)),'17:5'),
        ('NoOutput',include('charge'),'15:5'),
        ('NoRate',include('out'),'15:5'),
        ('ShortCap',one(quote,cap,'cap Rated;'),'15:5'),
        ('EmptyCap',include(),'15:5'),
        ('EmptyIdle',idle(include()),'15:5')):
        problem = at,outside
        yield name,text,problem
        later_stop = f'{len(text.splitlines())+1}:33',result
        yield name+'Recovery',text+later,{modes[0]:problem,modes[1]:problem,modes[2]:later_stop}
    yield 'EarlierEmpty',check,('12:5',outside)


def obligations():
    # A silent method still exposes the selected cap at each invocation.
    absent = one(quote,unit,'')
    both = include('print','rate','charge',src=other(quote))
    for label,src in (
        ('Missing',absent), ('MissingFirst',one(one(absent,middle,''),last,'')),
        ('MissingLast',one(absent,first,'')), ('Quiet',quiet(absent)),
        ('Expired',one(quote,unit,'    {{ effect @charge <- 1:UInt64 }};\n')),
        ('NoOther',one(both,unit,five)), ('NoRate',both),
        ('QuietOther',one(quiet(other(quote)),unit,five)), ('Masked',other(quote))):
        yield label+'Supply',src,startup(src)
    yield 'DistinctCaps',account(quote,'Twin'),('19:19',wrong)
    yield 'DistinctQuiet',account(quiet(quote),'Twin'),('18:19',wrong)
    yield 'Unknown',include('print','missing'),('5:33',unknown)
    yield 'UnknownAndReturn',include('print','missing')+later,('5:33',unknown)
    yield 'UnknownIdle',idle(include('missing','charge')),('5:19',unknown)
    yield 'UnselectedAlias',one(quote,'using symbol "std:io" @print;\n',''),('4:19',unknown)
    yield 'NoFreeName',include('adjust','out'),('5:19',unknown)
    yield 'Unselected',one(quote,'using symbol "std:io" @print;\n',''),('4:19',unknown)


def syntax():
    for name,entries,column,code in (
        ('Bare','using @out, @rate',25,19), ('NotSymbol','using rate',19,18),
        ('MissingComma','using @print using @charge',26,7),
        ('Double','using @print,, using @charge',26,19), ('CommaOnly',',',13,19),
        ('SemiEntry','using @print; using @rate',25,7),
        ('AliasHere','using @charge as @fee',27,7),
        ('Qualified','using Rate::@adjust',19,18), ('Member','val @tax:UInt64',13,19)):
        text = one(quote,cap,'cap Rated { '+entries+' }')
        issue = f'5:{column}',f'source read failed (code {code})'
        yield name,text,issue
        if name in ('Bare','MissingComma'):
            yield name+'Two', text+'proc later() -> { return 2 }\n', issue
    yield 'Mixed',one(quote,cap,cap+' with (@charge);'),('5:43',unknown)
    yield 'Extends',one(quote,cap,'cap Tiny; cap Rated extends Tiny { using @print, using @charge }'),(
        '5:21','source read failed (code 25)')


def check_group(name,jobs):
    rows = list(jobs)
    verify.verify(name,((final,*job) for job in rows))
    for label,text,want in rows:
        for mode in modes[:2]:
            log = (bp.out/'final'/label/mode).read_text()
            if name=='presentation':
                origin = 2 if label=='EarlierEmpty' else 5
                note = f':{origin}:1: related location'
                assert log.index(outside)<log.index(note),log
                if text.endswith(later):
                    assert log.index(note)<log.index(f':{len(text.splitlines())}:33: error: '+result),log
            if name=='syntax' and label.endswith('Two'):
                assert log.index(want[1])<log.index(':22:17: error: source read failed (code 20)'),log


if __name__=='__main__':
    for name,jobs in [('controls',controls),('presentation',admissions),('calls and identity',obligations),('syntax',syntax)]:
        check_group(name,jobs())
