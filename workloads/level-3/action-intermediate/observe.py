"""Check native text and region requests using the existing link observers."""
from subprocess import run


def observe(level, tool, out, caller, data):
    root = level.parents[1]
    for width in (32,64):
        for count in (None,0,1,5):
            label = f'Selections{width}_{count}'
            text = caller.split('    action bound =')[0]
            if count is not None:
                text += '    action bound = pick >>= k;\n'
                text += ''.join(f'    action saved{i} = bound();\n' for i in range(count))
            text = text.replace('make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}')
            folder = out/label
            folder.mkdir()
            (folder/'Client.cod').write_text(text+'}\ndemo();\n')
            (folder/'Ordinary.cod').write_bytes((out/'Forward/Ordinary.cod').read_bytes())
            data[label] = ('10 20 '* (count or 0),3 if count is None else 4,32 if count is None else 64,0)
    for label,(answer,requests,size,moves) in data.items():
        folder = out/label
        obj = folder/'client.o'
        run([tool,folder/'Client.cod',obj],check=True)
        sections = run(['size','-A',obj],check=True,capture_output=True,text=True).stdout
        text = sum(int(row.split()[1]) for row in sections.splitlines() if row.startswith('.text '))
        assert text
        run([root/'.deps/llvm/bin/clang','-O1','-DTRACE_MOVES','-Wl,--wrap=mremap',
             '-Wl,--wrap=cod_lang_region_reserve', level/'fixity-expressions/observe_move.c',
             level/'action-invocation-and-dispatch/reserve.c',obj,root/'build/lib/libcod-runtime.a',
             '-o',folder/'go'],check=True)
        p = run([folder/'go'],capture_output=True,text=True,check=True)
        (folder/'trace').write_text(p.stdout+p.stderr)
        log = p.stderr.splitlines()
        assert p.stdout.split()==answer.split(),(label,p)
        assert log[-1].split()[:4]==['requests',str(requests),'bytes',str(size)],(label,p)
        assert set(log[:-1]) <= {'move','large move'} and log.count('large move')==moves,(label,p)
        print(label,'.text',text,'requests',requests,'bytes',size,'large moves',moves,flush=True)
        (folder/'go').unlink()
        obj.unlink()
