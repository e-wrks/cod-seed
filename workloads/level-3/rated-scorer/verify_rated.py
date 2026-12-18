"""Check each public requirement independently of calls and method bodies."""
from scorers import (final, bp, modes, verify, one, later, argument, rated, literal, ordinary, receipt,
                     first, seven, thirteen, quiet, schedule,
                     mark, live_cases, variations, narrow, ambient, drop, cold, no_calls, expired,
                     distinct, startup, outside, wrong_return)


def ok():
    yield from schedule(rated,True)
    yield from live_cases()
    yield from variations()
    yield 'Ordinary',ordinary.replace('where [','∀['),mark('5226 5519 5521 5720')
    yield 'Members',literal,('21:11','source read failed (code 25)')
    yield 'Earlier',ordinary,('12:5','generic declarations use')


def admission():
    for name,remaining in [('AdjustLost','print'),('PrintLost','adjust')]:
        text = ambient(narrow(rated,remaining))
        for key,src in [(name,text),(name+'Cold',cold(text)),(name+'Unused',no_calls(text))]:
            line = src[:src.index(receipt)].count('\n')+1
            issue = f'{line}:5',outside
            yield key,src,issue
            end = f'{len(src.splitlines())+1}:33',wrong_return
            yield key+'Recovery',src+later,{modes[0]:issue,modes[1]:issue,modes[2]:end}


def demands():
    silent = quiet(rated)
    for name,src in [('NoFirst',one(silent,thirteen,'')),('ExpiredSilent',expired(silent)),
                     ('Expired',expired(rated)),('NeitherSupplied',drop(rated)),
                     ('NeitherSilent',drop(silent))]:
        yield name,src,startup(src)
    for label,src in [('Active',rated),('Quiet',silent)]:
        # Only the first use is covered. Its full scope ends before the second.
        once = one(one(drop(src),seven,''),first,'    {{\n'+thirteen+first+'    }};\n')
        yield label+'SecondMissing',once,startup(once)
        late = one(drop(src),seven,thirteen)
        yield label+'Late',late,startup(late)
        yield label+'SilentReporter',src.replace('behave @print(score(first))','score(first):void').replace(
            'behave @print(score(second))','score(second):void'),'19 19 19 19' if src==rated else ''
    # Startup composition is withheld on a bad independent procedure.
    combined = one(silent,thirteen,'')+later
    yield 'StartupRecovery',combined,(f'{len(combined.splitlines())}:33',wrong_return)
    alternate = one(distinct(rated,True),'cap Other with (@print,@adjust);','cap Other with (@adjust,@print);')
    for label,src in [('Reordered',alternate),('OtherLocal',distinct(rated,True)),('OtherFormal',distinct(rated,False)),
                      ('OtherQuiet',distinct(silent,True)),('OtherUncalled',no_calls(distinct(silent,False)))]:
        point = src[:src.index('    report(score,a,b);')].count('\n')+1
        issue = f'{point}:12',argument
        yield label,src,issue
        yield label+'Later',src+later,issue
    for index,component,args in [(32,'first','C,D'),(34,'second','A,B')]:
        src = one(rated,f'score({component})',f'score({component}) where [{args}]')
        issue = f'{index}:'+('39' if component=='first' else '40'),'operand checking failed (code 6)'
        yield component,src,issue
        yield component+'Later',src+later,issue


def run(group,jobs):
    rows = list(jobs)
    verify(group,((final,*row) for row in rows))
    for label,text,want in rows:
        if isinstance(want,tuple) and want[1]==argument:
            # Both actuals are invalid even though the nominal heads have identical ceilings.
            second = int(want[0].split(':')[0])+5
            for mode in modes[:2]:
                log = (bp.out/'final'/label/mode).read_text()
                assert f':{second}:12: error: '+argument in log,log
        if group!='admission': continue
        for mode in modes:
            if mode==modes[2] and text.endswith(later): continue
            log = (bp.out/'final'/label/mode).read_text()
            note = ':21:1: related location'
            assert log.index(note)>log.index(outside),log
            if text.endswith(later):
                assert log.index(f':{len(text.splitlines())}:33: error: '+wrong_return)>log.index(note),log


if __name__=='__main__':
    run('programs',ok())
    run('admission',admission())
    run('invocation and delivery',demands())
