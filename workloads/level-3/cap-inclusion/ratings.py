"""Pass the literal scoped scorer through report without adapting its declaration."""
from pathlib import Path
import sys

level = Path(__file__).resolve().parent.parent
sys.path.insert(0,str(level/'rated-scorer'))
import scorers as r
from verify_rated import run, ok, admission, demands
from cases import explicit, reverse
actual = r.mark("5226 5519 5621 5820")


def previous():
    for name,src,want in ok():
        if name=='Members':
            assert src==r.literal
            continue
        yield 'Historical'+name,src,want


def braced():
    for name,src,want in r.schedule(r.literal,True):
        yield 'Braced'+name,src,want
    yield 'SplitAndShared',reverse(r.literal),r.mark('5525 5220 5816 5625')
    yield 'SameOwner',r.shared(r.literal),actual
    yield 'PrivateOrder',explicit(r.renamed(r.literal),'B -> N,A -> S','D -> N,C -> S'),actual
    yield 'Cold',r.cold(r.literal),''
    yield 'BothLocal',r.local_supplies(r.literal),r.mark('5224 5519 5629 5820')
    yield 'NotInvoked',r.no_calls(r.drop(r.literal)),''
    silent = r.quiet(r.literal)
    yield 'Silent',silent,r.answer
    missing = r.one(silent,r.thirteen,'')
    yield 'SilentMissing',missing,r.startup(missing)
    for name,entries in [('Reverse','using @adjust, using @print'),
                         ('Repeated','using @adjust, using @print, using @adjust, using @print,')]:
        yield 'Braced'+name,r.one(r.literal,r.members,'cap Rated { '+entries+' }'),actual
    yield 'Ordinary',r.report,r.answer


def denied():
    for name,symbol in [('Print','adjust'),('Adjust','print')]:
        src = r.ambient(r.one(r.literal,r.members,'cap Rated { using @'+symbol+' }'))
        for suffix,text in [('Full',src),('Idle',r.cold(src))]:
            issue = ('40:5',r.outside)
            yield name+suffix,text,issue
            issue_end = f'{len(text.splitlines())+1}:33',r.wrong_return
            yield name+suffix+'Recovery',text+r.later,dict(zip(r.modes,(issue,issue,issue_end)))


def mismatch():
    two = r.one(r.literal,r.members,r.members+'\ncap Twin { using @adjust, using @print }')
    for owner in ('G','g'):
        text = r.one(two,'with Rated in '+owner,'with Twin in '+owner)
        yield 'Twin'+owner+'Later',text+r.later,('53:12',r.argument)


if __name__=='__main__':
    run('scoped inclusion',braced())
    run('admission',denied())
    run('distinct caps',mismatch())
    run('historical controls',previous())
    run('admission',admission())
    run('previous invocation and delivery',demands())
