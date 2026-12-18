"""Keep the scope of every test and the location of every refusal visible."""
from inputs import (bp, verify, one, scorer, ordinary, direct, nominal, answer, share,
                    cross, escape, unused, narrow, explicit, pair, grow, required,
                    reordered, renamed, redirected, mutate, offsets, fixed, different,
                    needs_allocation, stale, later, context)
from controls import crossed, scratch, combined, split_only


tool = bp.work/'final/build/bin/cod-booter'
two = '5212 5212 5512 5216 5716 5518'


def controls():
    yield tool,'Context',context,'7'
    yield tool,'Historical',ordinary,('11:5','generic declarations use')
    for name,src in [('Plain',direct), ('Cap',scorer), ('Parent',nominal)]:
        yield tool,name,src,answer
        yield tool,name+'Shared',share(src),answer
        for first,order in [(True,'SharedFirst'),(False,'SplitFirst')]:
            yield tool,name+order,pair(src,first),two if src==direct else combined
    for name,src in [('Plain',direct),('Action',scorer)]:
        no_source = offsets(src)
        # Keep the two surviving owners. Only the arithmetic is reduced.
        yield tool,name+'Offsets',no_source,'12 12 18'
        yield tool,name+'NoMiddle',one(src,'    behave @print(score(item));\n    root.past','    root.past'),'5212 5518'
        yield tool,name+'Growth',grow(src,32,'sn'),answer
    yield tool,'OneSelection',unused(scorer),'7'
    yield tool,'Bias',mutate(scorer),'5212 5512 5618'
    yield tool,'SameOrder',reordered(scorer),answer
    yield tool,'IndependentNames',renamed(scorer),answer
    yield tool,'WordMarker',scorer.replace('∀[','forall ['),answer
    for name,clause in [('Positions','s,n'),('Reversed','n -> N,s -> S'),('One','n -> N')]:
        yield tool,name,explicit(renamed(scorer),clause),answer
    yield tool,'NamedPair',pair(renamed(scorer),True,True),combined
    yield tool,'SameBias',one(scorer,'bias <- 0:UInt64','bias <- 9:UInt64'),'5221 5521 5527'
    yield tool,'DirectAliasStop',redirected(direct),('29:5','operand checking failed (code 1)')
    yield tool,'AmbientSupply',unused(required(scorer)),('31:5','the receiver requires a symbol outside the declared cap')
    yield tool,'AliasStop',redirected(scorer),('35:5','operand checking failed (code 1)')
    yield tool,'LocalSupply',required(scorer,True),'5215 5515 5521'


def errors():
    for tag,src in [('Direct',direct), ('Action',scorer)]:
        yield tag+'Crossed',share(cross(src)),crossed
        yield tag+'Escape',escape(src),scratch
    yield 'WrongPlacement',unused(different(scorer)),('30:5','operand checking failed (code 5)')
    yield 'SameOnly',share(narrow(scorer)),split_only
    yield 'SameOnlyIdle',unused(narrow(scorer)),split_only
    yield 'ReceiverOwner',unused(fixed(scorer)),split_only
    yield 'Stronger',unused(needs_allocation(scorer)),split_only
    renamed_method = one(narrow(scorer), 'Parsed[S,S]', 'Parsed[U,U]')
    yield 'RenamedNarrow',unused(one(renamed_method, 'const owner G, const owner S]', 'const owner G, const owner U]')),split_only
    yield 'Stale',stale(scorer),('35:38','operand checking failed (code 6)')


def rejected():
    for name,src,reason in errors():
        yield tool,name,src,reason
        yield tool,name+'Later',src+later,reason


if __name__ == '__main__':
    verify('exact and variants',controls())
    verify('disagreements',rejected())
