"""Whole clients from the two original #77 callers."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'cap-inclusion'))
from quotes import (bp, base, final, installed, verify, modes, later, one,
                    receipt, first, last, outside, startup, prepare)
import check_inclusions as old

quote = (here/'Quote.cod').read_text()
aliases = (here/'Aliases.cod').read_text()
trace = '19 42 19 48 90 19 42'
audit_trace = '19 42 19 42 7 19 42'
rated = 'cap Rated { using @print, using Rate::@adjust }'
rate = 'cap Rate { val @adjust:UInt64 }'
audit = 'cap Audit { val @adjust:UInt64 }'
unit = '    effect Rate::@adjust <- 1:UInt64;\n'
ninety = '    effect Audit::@adjust <- 90:UInt64;\n'
twin = 'cap Twin { using Rate::@adjust, using @print }'
bridge = 'cap Bridge { using Rate::@adjust }'
names = 'name binding failed (code 1)'
collision = 'name binding failed (code 5)'


def originals():
    for tool in installed:
        yield tool,'Original',quote,('2:5','source read failed (code 25)')
        yield tool,'Installed',aliases,trace
        yield tool,'Unrelated',one(aliases,'effect @charge','effect @audit'),audit_trace
        yield tool,'Reverse',aliases.replace('effect @rate','effect @tmp').replace(
            'effect @charge','effect @rate').replace('effect @tmp','effect @charge'),trace
        line = '    effect @rate <- 1:UInt64;\n'
        supplies = line+'    effect @audit <- 90:UInt64;\n'
        expired = one(aliases,line,'')
        yield tool,'Expired',expired,startup(expired)
        middle = one(expired,'    behave @print(read());\n    {{','    {{')
        yield tool,'Inner',one(middle,last,''),'19 48 90'
        wrong = one(aliases,'(@print,@charge)','(@print,@audit)')
        cold = wrong.split(line)[0]+'    assert true\n}\ndemo();\n'
        reason = 'operand checking failed (code 186)'
        yield tool,'Cold',cold,('14:5',reason)
        yield tool,'Ambient',one(cold,'    action read',supplies+'    action read'),('16:5',reason)
    yield base,'Original',quote,('2:12','source read failed (code 19)')
    for tool in (base,final):
        yield tool,'Historical',aliases,('7:35','source read failed (code 10)')


def formal(src,cap='Rated'):
    body = 'proc bill(action price:[-> UInt64] with '+cap+' in G) -> UInt64 ∀[const owner G] { return price() }\n'
    return one(src,'proc demo',twin+'\n'+body+'proc demo').replace('@print(read())','@print(bill(read))')


def idle(src):
    return src.split(receipt)[0]+receipt+'    assert true\n}\ndemo();\n'


def before(src):
    return one(one(src,unit+ninety,''),receipt,unit+ninety+receipt)


def inner(src,cap):
    return one(src,'        effect Rated::','        effect '+cap+'::')


def quiet(src):
    return one(one(src,'    behave @print(19:UInt64);\n',''),'self.price + Rate::@adjust','self.price')


def repeat(src):
    return one(src,rated,bridge+'\ncap Rated { using Rate::@adjust, using @print, using Bridge::@adjust, using Rate::@adjust }')


def traces():
    yield 'Exact',quote,trace
    yield 'Declarations',one(quote,rate+'\n'+audit,audit+'\n'+rate),trace
    yield 'Forward',one(quote,rate+'\n'+audit+'\n'+rated,rated+'\n'+audit+'\n'+rate),trace
    yield 'Members',one(quote,rate,'cap Rate { val @fee:UInt64, val @adjust:UInt64, val @age:UInt64 }'),trace
    yield 'Repeat',repeat(quote),trace
    yield 'ReadRated',one(quote,'+ Rate::','+ Rated::'),trace
    yield 'Coldest',idle(quote),''
    yield 'Ambient',idle(before(quote)),''
    yield 'Changed',one(quote,ninety+first,ninety+first+'    offer.price <- 44:UInt64;\n'),'19 42 19 51 90 19 45'
    yield 'Wide',one(quote,rate,bridge+'\n'+rate).replace('using @print, using Rate::','using @print, using Bridge::'),trace
    for outer in ('Rate','Rated'):
        initial = one(quote,unit,unit.replace('Rate::',outer+'::'))
        for other in ('Rate','Rated','Audit'):
            src = inner(initial,other)
            for order,text in enumerate((src,one(src,unit.replace('Rate::',outer+'::')+ninety,
                                                   ninety+unit.replace('Rate::',outer+'::')))):
                for caller,client in [('Direct',text),('Formal',formal(text))]:
                    yield outer+other+str(order)+caller,client,audit_trace if other=='Audit' else trace
    # Two independent adjustments can coexist if no ambiguous spelling is requested.
    both = one(quote,rated,'cap Rated { using @print, using Rate::@adjust, using Audit::@adjust }')
    yield 'Distinct',inner(both,'Rate'),trace
    yield 'Weighted',one(inner(both,'Rate'),'+ Rate::@adjust','+ Rate::@adjust + 10:UInt64 * Audit::@adjust'), '19 942 19 948 90 19 942'
    yield 'Shadow',one(inner(both,'Audit'),'+ Rate::@adjust','+ Rate::@adjust + 10:UInt64 * Audit::@adjust'), '19 942 19 112 7 19 942'
    direct = """proc f() -> UInt64 { return Rate::@adjust }
proc go() -> void { effect Rate::@adjust <- 22:UInt64; assert f() == 22 }
go();
"""
    yield 'DirectOnly',rate+'\n'+direct,''
    yield 'OnlyMember',rate+'\n',''
    # A bare symbol of the same spelling cannot satisfy or replace a qualified one.
    sibling = one(quote,rate,'symbol from "./Rate.cod" @adjust;\n'+rate)
    yield 'BareAndMember',one(sibling,unit,
        unit+'    effect @adjust <- 6:UInt64; behave @print(@adjust);\n'),'6 '+trace
    yield 'NoClient',rate+'\nassert true;\n',''
    yield 'NoReader',quote.split('region Shop')[0]+'assert true;\n',''


def requirements():
    absent = one(quote,unit,'')
    for label,text in [('AuditOnly',absent),('Silent',quiet(absent)),('Expired',one(absent,ninety+first,ninety)),
                       ('AtCaller',formal(absent)),('Unrelated',inner(absent,'Audit'))]:
        yield label,text,startup(text)
    yield 'InnerOnly',one(one(absent,ninety+first,ninety),last,''),'19 48 90'
    wrong = one(quote,'using Rate::','using Audit::')
    for tag,src,site in [('Admission',wrong,'14:5'),('Idle',idle(wrong),'14:5'),
                         ('AmbientIdle',idle(before(wrong)),'16:5'),('AmbientCalls',before(wrong),'16:5'),
                         ('NoPrint',idle(one(quote,rated,'cap Rated { using Rate::@adjust }')),'14:5')]:
        yield tag,src,(site,outside)
        later_stop = f'{len(src.splitlines())+1}:33',old.result
        yield tag+'Recovery',src+later,{modes[0]:(site,outside),modes[1]:(site,outside),modes[2]:later_stop}
    renamed = one(quote,'+ Rate::','+ Rated::')
    rejected = one(renamed,'proc demo','cap Wrong { using Audit::@adjust, using @print }\nproc demo')
    yield 'Written',idle(before(rejected)).replace('with Rated','with Wrong'),('17:5',outside)
    yield 'Twin',formal(quote,'Twin'),('19:19',old.wrong)
    yield 'TwinQuiet',formal(quiet(quote),'Twin'),('18:19',old.wrong)


def lookup():
    yield 'Missing',one(quote,'effect Rated::@adjust','effect Rated::@missing'),('19:16',names)
    yield 'UnknownWithReturn',one(quote,'effect Rated::@adjust','effect Rated::@missing')+later,('19:16',names)
    yield 'OtherKind',one(quote,'+ Rate::@adjust','+ Rated::@print'),('9:25',names)
    yield 'DirectAndIncluded',one(quote,rate,'cap Rate { using Audit::@adjust, val @adjust:UInt64 }'),('4:33',collision)
    yield 'NoHead',one(quote,'using Rate::','using Absent::'),('4:33',names)
    yield 'Inclusion',one(quote,'using Rate::@adjust','using Rate::@missing'),('4:33',names)
    yield 'MissingRead',one(quote,'+ Rate::@adjust','+ Audit::@missing'),('9:25',names)
    yield 'DifferentMember',one(quote,audit,'cap Audit { val @other:UInt64 }'),('16:12',names)
    yield 'Direct',one(quote,'+ Rate::','+ '),('9:25',names)
    yield 'Duplicate',one(quote,rate,'cap Rate { val @adjust:UInt64, val @adjust:UInt64 }'),('2:36',collision)
    yield 'Payload',one(quote,rate,rate.replace('UInt64','UInt8')),('2:24','name binding failed (code 2)')
    for index,(a,b) in enumerate([('Rate','Audit'),('Audit','Rate')]):
        text = one(quote,rated,'cap Rated { using @print, using '+a+'::@adjust, using '+b+'::@adjust }')
        yield 'Both'+str(index),text,('19:16',collision)
        yield 'Reading'+str(index),one(text,'+ Rate::','+ Rated::'),('9:25',collision)
        yield 'Including'+str(index),one(text,'region Shop','cap Higher { using Rated::@adjust }\nregion Shop'),('5:20',collision)


def diagnostics():
    for mode in modes:
        def log(label):
            return (bp.out/'final'/label/mode).read_text()

        for label,written in [('Missing','Rated::@missing'),('NoHead','Absent::@adjust'),
                              ('MissingRead','Audit::@missing'),('Inclusion','Rate::@missing'),
                              ('DifferentMember','Audit::@adjust')]:
            assert 'unknown cap member '+written in log(label),log(label)
        for stem in ('Both','Reading','Including'):
            for order in ('0','1'):
                note = log(stem+order)
                assert 'ambiguous cap member Rated::@adjust' in note,note
                assert 'Client.cod::Rate::@adjust' in note and 'Client.cod::Audit::@adjust' in note,note
        assert 'duplicate cap declaration Rate::@adjust' in log('Duplicate'),log('Duplicate')
        assert 'required symbol Rated::@adjust from ' in log('Written'),log('Written')
        for label in ('Written','AuditOnly','Silent','AmbientIdle'):
            assert 'Client.cod::Rate::@adjust' in log(label),log(label)
        if mode != modes[2]:
            for label,src,want in requirements():
                if label.endswith('Recovery'):
                    note = log(label)
                    assert note.index(outside)<note.index(':4:1: related location')<note.index(
                        f':{len(src.splitlines())}:33: error: '+old.result),note


def earlier():
    old.check_group('controls',old.controls())
    old.check_group('presentation',old.admissions())
    old.check_group('calls and identity',old.obligations())

    def syntax():
        for label,text,want in old.syntax():
            if label=='Qualified':
                want = '5:19',names
            if label=='Member':
                want = '15:5',outside
            yield label,text,want
    old.check_group('syntax',syntax())


if __name__=='__main__' and sys.argv[2:]==['previous']:
    earlier()
elif __name__=='__main__':
    verify.verify('aliases and unchanged drivers',originals())
    for group in (traces,requirements,lookup):
        verify.verify(group.__name__, ((final,*job) for job in group()))
    diagnostics()
