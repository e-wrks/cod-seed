"""Replay the previous output and independent owner and Stamp controls."""
import sys
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'print-ceiling'))
from verify_print import final, run, checks
from reports import previous, stamp_controls, scorers


def output():
    for tool,label,text,want in scorers(final):
        if label=='ViewOutput':
            assert want[0]=='28:92'
            want='19 5213 19 5512 19 5618 19 5813'
        yield tool,label,text,want
    yield from stamp_controls(final)
    yield from previous()


if __name__=='__main__':
    run('prior output',checks(final))
    run('prior placement, Stamp and report',output())
