"""Keep both console and silent observations from the print-ceiling comparison."""
from pathlib import Path
import sys

level = Path(__file__).resolve().parent.parent
sys.path.insert(0,str(level/'print-ceiling'))
from verify_print import checks, run, final
from examples import sample, ceiling, members
from cases import one


def clients():
    for tool,label,text,want in checks(final):
        if label in ('Public','PublicIdle'):
            assert want[0]=='2:12'
            if label=='Public':
                assert text==ceiling(sample,members)
            want = '19' if label=='Public' else ''
        yield tool,label,text,want
    attempt = (level/'cap-handler/Attempt.cod').read_text()
    attempt = one(attempt,'cap Reader with (@reject);','cap Reader { using @reject }')
    yield final,'FreeHere',one(attempt,'cap Ordinary;','cap Ordinary {}'),'41 1 43 99'


if __name__=='__main__':
    run('earlier output and here',clients())
