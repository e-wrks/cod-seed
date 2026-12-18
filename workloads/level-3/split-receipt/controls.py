"""Reproduce the installed clients and the pre-change private comparison."""
from inputs import (bp, verify, installed, nominal, direct, answer, share, narrow,
                    cross, escape, unused, explicit, scorer, ordinary, pair, renamed, context, redirected)

owner = 'operand checking failed (code 5)'
split_only = ('29:5','operand checking failed (code 2)')
stale = 'operand checking failed (code 6)'
gate = ('29:92','generic type instantiation')
crossed = ('18:14',owner)
scratch = ('19:31',owner)
combined = '5212 5312 5612 5316 5816 5618'


def historical():
    checks = dict(Ordinary=answer,Shared=answer,Cross=crossed,Scratch=scratch,
                  Scorer=('11:5','source read failed (code 7)'),
                  Historical=('29:24','source read failed (code 20)'))
    for tool in (bp.root/'build/bin/cod-booter',bp.root/'build/checked/bin/cod-booter'):
        yield tool,'Context',context.replace('∀[','where ['),('12:28','lexical record is outside')
        yield tool,'Alias',redirected(ordinary),('29:5','operand checking failed (code 1)')
        for label,src in installed():
            yield tool,label,src,checks[label]


def previous():
    tool = bp.work/'base/build/bin/cod-booter'
    yield tool,'Historical',ordinary,('11:5',"generic declarations use")
    yield tool,'Ordinary',direct,answer
    yield tool,'Context',context,'7'
    yield tool,'Cap',scorer,gate
    yield tool,'Idle',unused(scorer),gate
    yield tool,'Parent',nominal,answer
    yield tool,'Permute',renamed(nominal),answer
    yield tool,'SplitFirst',pair(nominal),combined
    yield tool,'SharedFirst',pair(nominal,True),combined
    yield tool,'Labels',explicit(nominal,'n -> N,s -> S'),answer
    yield tool,'Stale',explicit(nominal,'n,s'),('35:38',stale)
    yield tool,'SameOnly',share(narrow(nominal)),split_only
    yield tool,'Unused',unused(narrow(nominal)),split_only
    yield tool,'WrongDelivery',cross(share(direct)),crossed
    yield tool,'DeadScratch',escape(direct),scratch


if __name__ == '__main__':
    verify('installed',historical())
    verify('previous',previous())
