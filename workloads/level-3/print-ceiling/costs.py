"""Link actual objects and separate external observations from CoD output."""
from examples import base, final, caller, sample, ceiling, idle, silent, level, one
from cases import report, mark, silent as quiet, answer
from observe import link

trace = [10,20,10]*3+[10]
answers = '41 1 43 99'
order = '10 20 10 41 10 20 10 1 10 20 10 43 10 99'
attempt = (level/'cap-handler/Attempt.cod').read_text()


def observed():
    # No cap or symbol edits. The C observer writes to stderr.
    text = one(attempt,'region Grammar','proc "C" mark(n:UInt64) -> UInt64;\nregion Grammar')
    text = one(text,'    return p()', '    defer { mark(10:UInt64):void };\n    return p()')
    return one(text,'    val tag', '    defer { mark(20:UInt64):void };\n    val tag')


def main():
    for label,src,want in [('Silent',silent,''), ('Caller',caller,'19'), ('Output',ceiling(sample),'19'),
                           ('Cold',idle(ceiling(sample)),''), ('Report',report,answer)]:
        before = link(base,label,src,want)
        after = link(final,label,src,want)
        assert before==after
    link(base,'Earlier',sample,'19')
    link(final,'QuietEntries',quiet(mark(report)),'',[1,10,11,10,11,15,20,20,15,20,20])
    link(final,'Original',attempt,answers)
    marks = observed()
    link(final,'Observer',marks,answers,trace)
    text = one(marks,'proc "C" mark(n:UInt64) -> UInt64;\n','')
    for value in (10,20):
        text = one(text,f'mark({value}:UInt64):void',f'behave @print({value}:UInt64)')
    link(base,'EarlierTrace',text,order)
    link(final,'DeclaredTrace',one(text,'cap Ordinary;','cap Traced with (@print);').replace(
        'with Ordinary in g','with Traced in g'),order)


if __name__=='__main__':
    main()
