"""Build each reader in a different project root. Keep the two writer images immutable."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess as sp
import sys

here = Path(__file__).resolve().parent
stock = here.parents[1]/'level-2/saved-report-actions'
tool = Path(sys.argv[1]).resolve()
clang = Path('.deps/llvm/bin/clang').resolve()
runtime = Path('build/lib/libcod-runtime.a').resolve()
ident = ['--project-git-url','https://github.com/e-wrks/cod-seed','--project-stable-branch']


def run(label, program, declarations, originals, expect, branch='main'):
    path = tmp/label
    (path/'.cod/packages').mkdir(parents=True)
    (path/'Values.cod').write_text(declarations)
    (path/'__main__.cod').write_text(program)
    for name,data in originals.items():
        (path/name).write_bytes(data)
        (path/name).chmod(0o444)
    def check(*args):
        return sp.run(args, cwd=path, check=True, capture_output=False, stdout=sp.PIPE).stdout
    check(tool,*ident,branch,'--check-declarations','__main__.cod')
    check(tool,*ident,branch,'--emit-c-provider','__main__.cod','.')
    check(tool,*ident,branch,'__main__.cod','desk.o')
    check(clang,'desk.o',runtime,'-o','desk')
    answer = list(map(int,check('./desk').split()))
    assert answer == expect*2, (label,answer)
    images = {p.name:p.read_bytes() for p in path.glob('*.dbmr')}
    assert len(images)==2 and (not originals or originals==images)
    print(label, answer, 'object', (path/'desk.o').stat().st_size, 'images',sorted(map(len,images.values())))
    return images


with TemporaryDirectory() as folder:
    tmp = Path(folder)
    defs = (stock/'Values.cod').read_text()
    original = (here.parent/'fused-action-evidence/Desk.cod').read_text()
    output = [17,43,41]
    saved = run('write',original,defs,{},output)
    # The two fields point at different receivers with identical data.
    # Decode just this layout as an independent observation of the stored tags.
    for name,data in sorted(saved.items()):
        def word(offset):
            return int.from_bytes(data[offset:offset+8],'little')
        tags = word(32), word(48)
        assert min(tags)>=1<<63 and tags[0]!=tags[1]
        for locator in [word(24),word(40)]:
            assert [word(locator),word(locator+8)]==[17,43]
        print(name, 'direct tags', *(hex(i) for i in tags))
    reader = original.replace('true));','false));')
    run('read',reader,defs,saved,output)
    a,b,c = map(reader.index,['data First','data Last','data Pair'])
    reverse = reader[:a]+reader[b:c]+reader[a:b]+reader[c:]
    spare = 'data Other { l:UInt64, r:UInt64 }\nconst proc Other.(())() -> ReportId { return self.l:ReportId }\n'
    changed = (reverse[:a]+spare+reverse[a:]).replace('ReportId','Id').replace('Issued','Receipt')
    changed = changed.replace('{ Id, Receipt }','{ ReportId as Id, Issued as Receipt }')
    run('reorder',changed,defs,saved,output)
    run('unknown',reader.replace('Last','Unavailable'),defs,saved,[92])
    run('incompatible',reader.replace('Last { l:UInt64, r:UInt64','Last { r:UInt64, l:UInt64'),defs,saved,[92])
    run('branch',reader,defs,saved,[92],'other')
    # No selection may be granted even if the first field would be usable.
    # Use copies for an image with an unregistered second tag and one with a RAM ordinal.
    for tag in [2**64-1,1]:
        invalid={n:d[:48]+tag.to_bytes(8,'little')+d[56:] for n,d in saved.items()}
        run('tag'+str(tag),reader,defs,invalid,[92])
    projected = (here/'reader/Stored.cod').read_text()
    stock_values=[11,3,12,13,14,4,41]
    stock_images=run('stock',projected,defs,{},stock_values)
    read_stock=projected.replace('true));','false));')
    seq=defs.split('export data ')
    more=seq[0]+'export data Spare { id:UInt64 }\n'+''.join('export data '+x for x in seq[:0:-1])
    alias=read_stock.replace('Issued','Printed').replace('BatchId, Printed','BatchId, Issued as Printed')
    run('aliases',alias,more,stock_images,stock_values)
    run('absent',read_stock.replace('make Issued[ReportId]','make Amended[ReportId]'),defs,stock_images,[92])
