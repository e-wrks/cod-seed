"""Agreement, fresh substitutions at the two expression sites, and independent supplies."""
from cases import (bp, verify, later, argument, error6, ordinary, report, plain, local, shared,
                   narrowed, restricted, parent, explicit, swapped, renamed, reverse, only, second,
                   emit, fee, printer, decorate, margin, expired, shadow, mismatch, silent,
                   first_wrong, last_wrong, alternate_owner, only_second, captured, unselected,
                   repeated, private_actual, renamed_formal, others, written, answer, direct_answer)
from entries import same,different
from verify import modes
tool = bp.work/'final/build/bin/cod-booter'
supply = 'this scalar symbol supply is unproved at its use'


def comparisons():
    yield 'Proposal',report,answer
    yield 'Local',local(report),answer
    yield 'Direct',plain,direct_answer
    yield 'OldSpelling',ordinary,('11:5','generic declarations use')
    yield 'Parent',parent(report),('27:5','generic call instantiation')
    yield 'NoCaller',report.split('proc exercise')[0]+'behave @print(7:UInt64);\n','7'
    yield 'Reverse',reverse(report),'5512 5213 5813 5618'
    yield 'TwiceSame',repeated(report),'5213 5213 5618 5618'
    yield 'Explicit',explicit(report),answer
    yield 'ExplicitOuter',others(report),answer
    yield 'Shared',shared(report),answer
    yield 'SharedOuter',narrowed(shared(report)),answer
    yield 'DirectShared',shared(local(restricted(report))),answer
    yield 'Other',second(report),same
    yield 'OtherOwner',alternate_owner(report),same
    yield 'OtherEntry',second(report,True),different
    yield 'LocalFee',fee(report,True),'5216 5515 5621 5816'
    yield 'NoPrint',silent(report),''
    yield 'Margin',margin(report),'5214 5513 5619 5814'
    yield 'Restore',shadow(report),'5214 5513 5627 5822'
    yield 'ReceiverPrint',captured(report),'19 5213 19 5512 19 5618 19 5813'
    yield 'OneReport',only(report),'5213 5512'
    yield 'SecondReport',only_second(report),'5618 5813'
    yield 'Ascii',report.replace('∀[','forall ['),answer
    yield 'Named',explicit(report,'B -> N,A -> S','D -> N,C -> S'),answer
    yield 'Reordered',explicit(swapped(report),'B,A','D,C'),answer
    yield 'OrderAndLabels',explicit(swapped(report),'B,A','C -> S,D -> N'),answer
    yield 'RenameMethod',explicit(renamed(report)),answer
    yield 'RenameActual',explicit(private_actual(report),'B -> N,A -> S','C,D'),answer
    yield 'RenameFormal',explicit(renamed_formal(report),'B,A','C -> Bytes,D -> Nodes'),answer
    yield 'Everything',explicit(renamed_formal(private_actual(renamed(report))),'A -> Bytes,B -> Nodes','D,C'),answer


def errors():
    yield 'NarrowOuter',narrowed(report),('48:5',error6)
    yield 'OtherCap',mismatch(report),('49:12',argument)
    yield 'FixedG',written(report),('48:5',error6)
    yield 'Restricted',shared(restricted(report)),('48:12',argument)
    yield 'RestrictedSecond',shared(only_second(restricted(report))),('51:12',argument)
    yield 'RestrictedOuter',shared(narrowed(restricted(report))),('48:12',argument)
    yield 'First',first_wrong(report),('30:39',error6)
    yield 'Second',last_wrong(report),('31:40',error6)
    yield 'OnlySharedFirst',shared(first_wrong(report)),('30:39',error6)
    yield 'OnlySharedSecond',shared(last_wrong(report)),('31:40',error6)
    yield 'WrongInnerG',explicit(report,'A,B','G,D'),('31:40',error6)
    yield 'FirstReordered',explicit(swapped(report),'A,B','D,C'),('30:39',error6)
    yield 'SecondReordered',explicit(swapped(report),'B,A','C,D'),('31:40',error6)
    yield 'NotPublic',explicit(renamed(report),'A -> U,B -> V','C,D'),('30:44','the selected declaration has no parameter')


def checks():
    yield from comparisons()
    for name,text,outcome in errors():
        yield name,text,outcome
        yield name+'Later',text+later,outcome
    yield 'Unselected',unselected(report),('30:12','name binding failed (code 1)')
    yield 'Uncovered',fee(report,False),('38:5','the receiver requires a symbol outside the declared cap')
    yield 'MissingMargin',margin(report,False),('55:1',supply)
    yield 'ExpiredMargin',expired(report),('56:1',supply)
    # Independent procedure-symbol limits. Keep them distinct from builtin print.
    yield 'InlineOut',emit(report),('49:12','name binding failed (code 8)')
    yield 'NamedOut',printer(report),('50:5','operand checking failed (code 11)')
    yield 'Dynamic',decorate(report),{
        mode: ('31:19','native lowering failed (code 1)') if mode=='--run'
        else ('31:26','scoped symbolic procedure checking is outside') for mode in modes}


if __name__=='__main__':
    verify('report pair',((tool,*job) for job in checks()))
