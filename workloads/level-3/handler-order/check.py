"""Check each real client for declarations, provider output and execution."""
from composition import (v, stops, draft, earlier, base, no_handler, outside,
                         concrete, extracted, private, schedules, obligations, fees)


def controls():
    yield 'trial','Earlier',earlier,('7:35','source read failed (code 10)')
    yield 'trial','Extracted',extracted(),('7:35','source read failed (code 10)')
    for tool in ('first','checked'):
        yield tool,'Order',draft,('5:5','source read failed (code 25)')
        yield tool,'Extracted',extracted(),base
    yield 'reference','Order',draft,('15:12',v.limit)
    for tool in ('reference','trial'):
        yield tool,'Concrete',concrete(),base


def jobs(tool):
    src=draft if tool=='trial' else earlier
    for group in (schedules,obligations,fees):
        for row in group(src):
            yield tool,*row
    if tool=='trial':
        for row in private():
            yield tool,*row


def check(rows):
    rows=list(rows)
    stops.reproduce(rows)
    for tool,name,text,expected in rows:
        if not isinstance(expected,tuple):
            continue
        for mode in ('--check-declarations','--emit-c-provider','--run'):
            log=(v.out/tool/name/mode).read_text()
            if expected[1]==no_handler:
                assert "Client.cod::@reject')" in log,log
            if expected[1]==outside:
                cap='NeedsToken' if name.startswith('Guard') else 'CanReject'
                line=text.split('cap '+cap+' with')[0].count('\n')+1
                assert f':{line}:1: related location' in log,log


if __name__=='__main__':
    for src in (earlier,draft):
        assert next(schedules(src))[1]==src
    check(controls())
    for profile in ('first','checked','trial'):
        check(jobs(profile))
