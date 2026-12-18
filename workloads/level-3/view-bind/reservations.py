"""Measure requested regional bytes independently of the owner's initial capacity."""
from subprocess import run


def observe(root, tool, output, caller):
    observer = root/'workloads/level-3/action-invocation-and-dispatch/reserve.c'
    for width,initial in ((32,36),(64,48)):
        for count in (None,0,1,5):
            folder = output/f'cost-{width}-{count}'
            folder.mkdir()
            (folder/'Ordinary.cod').write_bytes((tool.parents[1]/'Ordinary.cod').read_bytes())
            code = caller.split('    action bound =')[0]
            if count is not None:
                code += '    action bound = x >>= k;\n' + '    behave @print(bound());\n'*count
            code += '}\nexercise();\n'
            path = folder/'Client.cod'
            path.write_text(code.replace('make region {}',f'make region({width}:UInt64 -> ptr_bits) {{}}'))
            obj = folder/'client.o'
            run([tool,path,obj],check=True)
            run([root/'.deps/llvm/bin/clang','-O1','-Wl,--wrap=cod_lang_region_reserve',
                 observer,obj,root/'build/lib/libcod-runtime.a','-o',folder/'go'],check=True)
            p = run([folder/'go'],capture_output=True,text=True,check=True)
            assert p.stdout.split()==(['115']+['75']*(count-1) if count else []),p
            n,size = (4,initial) if count is None else (5,initial+32)
            assert p.stderr.strip()==f'requests {n} bytes {size} excluding stress {size}',p
            print(folder.name,p.stderr.strip(),flush=True)
            (folder/'trace').write_text(p.stdout+p.stderr)
            (folder/'go').unlink()
            obj.unlink()
