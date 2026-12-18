"""Replay the previous matrix, plus scorer-only prints and the independent Stamp."""
from examples import answer, base, final, report, output, captured, local, stamped, ceiling
from verify_print import run, stop, recovery, outside
from check import checks


def scorers(tool):
    for label,src in [('Report',report),('Direct',local(report))]:
        # Keep the selection so that the only print is in the receiver.
        text = src
        for item in ('first','second','a','b'):
            text = text.replace(f'behave @print(score({item}))',f'score({item}):void')
        inside = captured(text)
        repair = text.replace('    score(',output+'    score(')
        cold = inside.split('    own region s:')[0]+'    assert true\n}\nexercise();\n'
        yield tool,label+'Quiet',text,''
        yield tool,label+'AtUse',repair,'19 19 19 19'
        if tool==base:
            yield tool,label+'Only',inside,'19 19 19 19'
            yield tool,label+'Cold',cold,''
        else:
            yield from recovery(tool,label+'Only',inside)
            yield tool,label+'Cold',cold,stop(cold)
    yield tool,'ViewOutput',ceiling(captured(report)),('28:92','generic type instantiation')
    if tool==base:
        yield tool,'ReceiverPrint',captured(report),'19 5213 19 5512 19 5618 19 5813'
        yield tool,'Proposal',report,answer


def stamp_controls(tool):
    outcomes = dict(Charged='5226 5525 5625 5820', Local='5226 5525 5631 5826',
                    Inside=('40:5',outside), Unused=('40:5',outside),
                    Absent=('58:1',"call 'exercise' needs the startup procedure"),
                    Expired=('61:1',"call 'exercise' needs the startup procedure"),
                    NoCapture=('58:1','this scalar symbol supply is unproved'),
                    StampOutput=('39:5','operand checking failed (code 11)'))
    for name,text in stamped().items():
        yield tool,'Stamp'+name if name!='StampOutput' else name,text,outcomes[name]


def previous():
    for label,text,want in checks():
        if label=='ReceiverPrint':
            assert text == captured(report)
            want = stop(text)
        yield final,'Pair'+label,text,want


if __name__=='__main__':
    run('placement and stamp', (row for tool in (base,final)
                                for row in (*scorers(tool),*stamp_controls(tool))))
    run('report regressions',previous())
