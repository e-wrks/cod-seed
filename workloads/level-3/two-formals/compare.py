"""Static comparisons first. All CoD runs use the normal private driver modes."""
from inputs import (bp, verify, installed, baseline, live, ordinary_cases, loans, use, one,
                    draft, concrete, installed_edit, line, operands, reverse, extra_calls,
                    both, readonly, two_writes, two_reads, repeat, split, reverse_split,
                    alt, repeat_answer, split_answer, values, cases, rejects, specialize,
                    Rejected, argument, access, reading)


def static():
    # Refuse the unwitnessed call before any output, even in an unused body.
    denied = one(readonly, 'exercise(false);\n', '')
    unused = one(denied,'exercise(true);','behave @print(7:UInt64);')
    for src, at, reason in (
        (denied,'41:36','writable'), (unused,'41:36','writable'),
        (one(denied, operands,reverse),'41:31','writable'),
        (one(unused, operands,reverse),'41:31','writable'),
        (one(both,line.replace(operands,two_reads),line.replace(operands,two_reads)+'\n'+line),'42:36','writable'),
        (loans.wrong_owner(draft),'42:36','different owner'),
        (loans.wrong_owner(one(draft,operands,reverse)),'42:31','different owner'),
        (one(draft,'with Ordinary in g = bump','with Other in g = bump'),'41:36','different cap')
    ):
        try:
            specialize(src)
        except Rejected as bad:
            assert str(bad).startswith(at+': '+reason),bad
            print('closed admission rejected at',bad)
        else:
            raise AssertionError(at)


def admitted():
    tool = use('Native')
    yield tool,'Literal',draft,('23:5',reading)
    yield tool,'Control',concrete,live
    yield tool,'Semicolon',installed_edit,live
    for name,text,answer in ordinary_cases():
        yield tool,'Ordinary'+name,loans.migrated(text),answer
    for name,text,answer,_ in cases():
        src, keys = specialize(text)
        assert len(keys)==1
        yield tool,'Closed'+name,src,answer
    for name,text,answer,n in (
        ('Repeat',repeat,repeat_answer,1),
        ('Split',split,split_answer,2),
        ('Reversed',reverse_split,'50 50 49 49 0 50 50 50 50 1',2),
        ('DifferentEntry',alt,'50 58 50 49 0 50 50 49 50 1',1),
        ('BothValues',extra_calls(two_reads),values,1),
        ('BothWritable',extra_calls(two_writes),'50 50 49 1 50 50 49 0',1),
    ):
        src, keys = specialize(text)
        assert len(keys)==n
        print(name,keys,flush=True)
        yield tool,name,src,answer
    # Invalid clients must not be accepted just because the adapter read
    # a claim. The native reader checks the actual receiver implementation.
    forged = one(draft, 'action change:[ref UInt64 in g', 'action change:[UInt64')
    yield tool,'Forged',specialize(forged)[0],('40:5','operand checking failed (code 186)')


def negative():
    tool = use('NativeNegative')
    # No bind requirement, implementation, receiver or operator in this root.
    plain = use('NoMonad')
    lib = plain.parents[1]/'lib/cod/monad'
    for path in lib.glob('*.cod'):
        path.unlink()
    (lib/'__modu__.cod').write_text('export cap Ordinary;\nexport cap Other;\n')
    yield plain,'Alone',concrete,live
    caps = one(concrete,'using "monad" Ordinary','using "monad" { Ordinary, Other }')
    wrong = one(caps,'with Ordinary in g = bump','with Other in g = bump')
    yield plain,'SecondCap',wrong,('41:36',argument)
    yield plain,'SecondCapLater',wrong+bp.later,('41:36',argument)
    owner = 'operand checking failed (code 6)'
    expected = {
        'Untaken': ('28:25',access),
        'Unused': ('28:25',access),
        'WrongOwner': ('42:19',owner),
        'WrongBit': ('43:19',owner),
        'PassValue': ('41:36',argument),
        'PassWrite': ('41:31',argument),
        'PassBoth': ('41:31',argument),
        'Copy': ('28:25','operand checking failed (code 5)'),
        'ReadonlyActual': ('41:26',argument),
    }
    for name,src in rejects():
        yield tool,name,src,expected[name]
        yield tool,name+'Later',src+bp.later,expected[name]


if __name__=='__main__':
    static()
    verify('installation',installed())
    verify('private baseline',baseline())
    verify('ordinary, exact and closed',admitted())
    verify('native diagnostics',negative())
