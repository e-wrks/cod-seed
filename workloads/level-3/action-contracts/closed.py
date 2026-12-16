"""Finite backend control. No access to application expressions during expansion."""
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
prior = here.parent / 'action-capabilities/native'


def prepare(w, reverse=False, direct=False):
    subprocess.run([sys.executable, prior/'materialize.py', w] + (['--reverse'] if reverse else []), check=True)
    lib = w/'lib/cod/monad/__modu__.cod'
    library = ''.join(x for x in lib.read_text().splitlines(True) if not x.startswith('export type Number'))
    lib.write_text(library.replace('NumberReading', 'Reading').replace('NumberGate', 'Gate'))
    # One public overload name. The direct variant hits owner proof at x >>= k.
    # Preserve two worker bodies when staging that operation outside the family.
    path = w/'Relay.cod'
    relay = path.read_text().replace('twiceGate', 'viaGate').replace('twiceReading', 'viaReading')
    for policy in ['Gate', 'Reading']:
        worker = 'via'+policy
        signature = relay[relay.index('proc '+worker):].split(' {\n')[0]
        if direct:
            relay = relay.replace(worker, 'twice')
        else:
            relay = relay.replace('export proc '+worker, 'proc '+worker)
            relay += 'export '+signature.replace(worker, 'twice')+' { return '+worker+'(x,k,h) }\n'
    path.write_text(relay)
    client = (prior/'Use.cod').read_text().replace('NumberReading, ', '').replace('NumberReading', 'Reading')
    client = client.replace('{ twiceGate, twiceReading }', 'twice').replace('twiceGate', 'twice').replace('twiceReading', 'twice')
    (w/'Use.cod').write_text(client)
    return client


if __name__ == '__main__':
    prepare(Path(sys.argv[1]))
