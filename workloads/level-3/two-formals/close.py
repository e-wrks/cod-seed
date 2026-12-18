"""Closed, positional comparison for the pinned decide declaration only.

Read the two witnesses from their own arguments. No analysis of the policy
value or the chosen receiver bodies. The native compiler must still validate
the presentations, body, calls, owner equations and publication.
"""
from dataclasses import dataclass
from pathlib import Path
import re

draft = Path(__file__).with_name('Decide.cod').read_text()
header = draft[draft.index('proc decide('):draft.index('    view saved:')]
parameter = re.compile(
    r'^    action (\w+):\[(.*?) -> UInt64\] with (\w+) in (\w+) = \w+;$', re.M)
producer = re.compile(
    r'^    action (\w+):\[-> ref (const )?UInt64 in (\w+)\] with (\w+) in (\w+) = \w+;$', re.M)
call = re.compile(r'\bdecide\((\w+),(\w+),(\w+),(\w+\.post)\)')


@dataclass(frozen=True)
class Contract:
    mode: str
    cap: str
    owner: str
    target: str = ''


class Rejected(ValueError):
    """Report the actual in the original client. No program is emitted."""


def admit(text, occurrence, arguments):
    def reject(i, reason):
        offset = occurrence.start(i)
        raise Rejected(f"{text.count(chr(10), 0, offset)+1}:{offset-text.rfind(chr(10), 0, offset)}: {reason}")

    x, f, k = arguments
    if x.mode not in ('ref', 'ref const') or x.owner != x.target:
        reject(1, 'expected one loan from the receiver owner')
    for i, a in enumerate((f, k), 2):
        if a.cap != x.cap:
            reject(i, 'different cap')
        if a.owner != x.owner or (a.target and a.target != x.owner):
            reject(i, 'different owner')
        if a.mode == 'ref UInt64' and x.mode != 'ref':
            reject(i, 'writable input requires a writable receipt')
        if a.mode not in ('UInt64', 'ref UInt64'):
            reject(i, 'unrepresented continuation')
    if x.cap != 'Ordinary':
        reject(1, 'unrepresented cap')
    return x.mode, f.mode, k.mode, x.cap


def specialize(text):
    # This adapter has a single straight-line fixture with unique names.
    start, body = text.index('proc decide('), text.index('proc exercise(')
    template, client = text[start:body], text[body:]
    signature = template[:template.index(" {\n")+3]
    assert signature in (header,header.replace("write:const bool in G","write:bool"))
    assert client.count('proc exercise(') == 1
    declarations = {}
    for pattern in (producer, parameter):
        for m in pattern.finditer(client):
            if pattern is producer:
                name, ro, target, cap, owner = m.groups()
                contract = Contract('ref const' if ro else 'ref', cap, owner, target)
            else:
                name, mode, cap, owner = m.groups()
                slot = re.fullmatch(r'ref UInt64 in (\w+)', mode)
                contract = Contract('ref UInt64', cap, owner, slot[1]) if slot else Contract(mode, cap, owner)
                assert slot or mode == 'UInt64'
            assert name not in declarations
            declarations[name] = contract, body + m.end()
    assert client.count('    action ') == len(declarations)

    uses = list(call.finditer(text, body))
    assert uses and len(uses) == client.count('decide(')
    instances = {}
    admitted = {}
    for use in uses:
        actuals = [declarations[name] for name in use.groups()[:3]]
        assert all(end <= use.start() for _, end in actuals)
        key = admit(text, use, [c for c, _ in actuals])
        admitted[use.start() - body] = key
        if key in instances:
            continue
        result, p, q, cap = key
        def slot(mode):
            return mode + (' in G' if mode == 'ref UInt64' else '')
        definition = signature.replace('-> A]', f'-> {result} UInt64 in G]')
        for role, mode in [('P', p), ('Q', q)]:
            definition = definition.replace(f'∃[arg {role}, A -> {role}] ', '')
            definition = definition.replace(f'[{role} ->', f'[{slot(mode)} ->')
        definition = definition.replace('with M ', f'with {cap} ').replace('cap M, view A, ', '')
        reception = 'const ref' if result == 'ref const' else 'ref'
        code = template[len(signature):].replace('view saved:A :=', reception + ' saved =')
        name = 'decide' + (str(len(instances)) if instances else '')
        instances[key] = name, definition.replace('proc decide(', f'proc {name}(') + code
    def rename(m):
        key = admitted[m.start()]
        return m[0].replace('decide(', instances[key][0] + '(')
    return text[:start] + ''.join(code for _, code in instances.values()) + call.sub(rename, client), list(instances)


if __name__ == '__main__':
    import sys
    if not __debug__:
        raise SystemExit('Enable assertions for this experiment')
    try:
        closed, keys = specialize(Path(sys.argv[1]).read_text())
    except Rejected as issue:
        raise SystemExit(f'{sys.argv[1]}:{issue}')
    print(keys, file=sys.stderr)
    sys.stdout.write(closed)
