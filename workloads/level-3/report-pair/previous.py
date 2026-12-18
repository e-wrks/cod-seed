"""Private 0d4c6cb boundary. Preserve the old diagnostics separately."""
from cases import (bp, verify, report, ordinary, plain, local, parent, shared,
                   restricted, narrowed, error6, argument, answer, direct_answer)


def baseline():
    tool = bp.work/'base/build/bin/cod-booter'
    gate = ('27:92','generic type instantiation')
    yield tool,'Ordinary',ordinary,('11:5','generic declarations use')
    yield tool,'Plain',plain,direct_answer
    yield tool,'Narrow',narrowed(plain),('41:5',error6)
    yield tool,'Proposal',report,gate
    yield tool,'Idle',report.split('proc exercise')[0]+'behave @print(7:UInt64);\n',gate
    yield tool,'Local',local(report),answer
    yield tool,'Parent',parent(report),('27:5','generic call instantiation')
    yield tool,'Restricted',shared(local(restricted(report))),('29:5',argument)


if __name__ == '__main__':
    verify('previous',baseline())
