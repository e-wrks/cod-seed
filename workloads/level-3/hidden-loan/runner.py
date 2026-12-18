"""Run the fixed #81 slice through the CoD checker and the ordinary private booter."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import resource
import sys

here = Path(__file__).resolve().parent
library = (here/'Support.inc').read_text()
delivery = (here/'Delivery.inc').read_text()
leaf,lookup,client = [(here/f'{key}.inc').read_text() for key in ('Leaf','Lookup','Client')]
source = leaf+lookup+client
sample = 'demo(true,false,true,false);\n'


def check(work,source):
    result = run([work/'base/build/receipts/check'],text=True,input=source,capture_output=True,check=True)
    if result.stderr:
        assert not result.stdout
        return None,result.stderr
    assert result.stdout
    return library+delivery+result.stdout,''


def main():
    resource.setrlimit(resource.RLIMIT_STACK,(64 << 20,resource.getrlimit(resource.RLIMIT_STACK)[1]))
    work = Path(sys.argv[1]).resolve()
    text = Path(sys.argv[2]).read_text() if len(sys.argv)>2 else source
    mode = sys.argv[3] if len(sys.argv)>3 else '--run'
    body,notes = check(work,text)
    if notes:
        sys.stderr.write(notes)
        return 8
    with TemporaryDirectory(dir=work) as tmp:
        path = Path(tmp)/'Use.cod'
        path.write_text(body+sample)
        if mode=='--lower':
            sys.stdout.write(path.read_text())
            return 0
        tool = work/'trial/build/bin/cod-booter'
        if mode in ('--check-declarations','--run'):
            return run([tool,mode,path]).returncode
        if mode=='--emit-c-provider':
            return run([tool,mode,path,sys.argv[4]]).returncode
        return 2


if __name__=='__main__':
    sys.exit(main())
