"""Bounded source experiment for the niladic bodies in the two draft examples."""
from dataclasses import dataclass
from pathlib import Path
import re

here = Path(__file__).resolve().parent
native = here / 'native'
level2 = here.parents[1] / 'level-2'


@dataclass(frozen=True)
class Group:
    start: int
    subject: str
    parent: str
    body: str


def syntax(text):
    # No nested statements in these methods. Preserve source text and byte sites.
    for m in re.finditer(r'(?m)^(?:export )?data (\w+) <: (\w+) \{((?:[^{}]|\{[^{}]*\})*)\}', text):
        yield Group(m.start(), *m.groups())


method = re.compile(r'(export )?(const )?(func|proc) (?:(\w+)\.)?(\w+)\(\) -> (\w+) (\{[^{}]*\})')


class View:
    def __init__(self, name, public):
        self.name, self.public = name, public
        self.parents = {}
        self.methods = {}

    def add(self, origin, group, names, permission=True):
        if not permission or names.get(group.subject, group.subject) != self.name:
            raise ValueError('authority')
        parent = names.get(group.parent, group.parent)
        self.parents.setdefault(parent, (origin,group.start))
        at = 0
        for m in method.finditer(group.body):
            if group.body[at:m.start()].strip():
                raise ValueError('storage')
            at = m.end()
            publish, access, kind, explicit, op, result, body = m.groups()
            if explicit and names.get(explicit,explicit) != self.name:
                raise ValueError('receiver')
            if publish and not self.public:
                raise ValueError('private')
            identity = (origin, group.start, m.start())
            # All inputs are niladic. Neither result nor enclosing abstract
            # parent separates overloads.
            key = (op, bool(access))
            if key in self.methods and self.methods[key][0] != identity:
                raise ValueError('duplicate')
            self.methods[key] = identity, kind, result, body
        if group.body[at:].strip():
            raise ValueError('storage')

    def demand(self, parent, op, result, ceiling='proc'):
        if parent not in self.parents or (op,True) not in self.methods:
            raise ValueError('missing')
        site, kind, actual, _ = self.methods[op,True]
        if actual != result or (kind == 'proc' and ceiling == 'func'):
            raise ValueError('signature')
        return site

    def lower(self, representation):
        text = representation + ''.join(f'data {self.name} <: {p};\n' for p in self.parents)
        for (op, const), (_, kind, result, body) in self.methods.items():
            # The old reader requires explicit statement separators.
            body = re.sub(r'\)\n( +)(?=emit\(|self\.)', r');\n\1',body)
            text += ('export ' if self.public else '') + ('const ' if const else '')
            text += f'{kind} {self.name}.{op}() -> {result} {body}\n'
        return text


def reject(reason, run):
    try:
        run()
    except ValueError as exc:
        assert str(exc) == reason, exc
    else:
        raise AssertionError(reason)


def trials(w, case):
    for f in ['Counted','CountUse']:
        (w/(f+'.cod')).write_text((native/(f+'.cod')).read_text())
    for name, client in [('Price', level2/'knowhow/rendering/CheckPrice.cod'), ('Tray',native/'CheckTray.cod')]:
        original = (native/(name+'.cod')).read_text()
        groups = list(syntax(original))
        assert len(groups) == (2 if name == 'Price' else 3)
        representation = original[:groups[0].start]
        if name == 'Tray':
            representation = 'using "./Counted.cod" { Counted, Measured }\n'+representation
        for order, rows in [('Forward',groups), ('Backward',groups[::-1])]:
            view = View(name,True)
            for g in rows:
                view.add(name,g,{})
            if name == 'Tray':
                assert list(view.parents) == ['Counted','Measured']
                one = view.demand('Counted','size','UInt64')
                assert one == view.demand('Measured','size','UInt64')
                view.demand('Counted','is_empty','bool')
                reject('signature', lambda: view.demand('Measured','size','bool'))
                partial = View(name,True)
                for g in groups[:2]:
                    partial.add(name,g,{})
                partial.demand('Counted','size','UInt64')
                reject('missing',lambda: partial.demand('Counted','is_empty','bool'))
                reject('storage',lambda: view.add(name,Group(4,name,'Counted',' extra:UInt64 '),{}))
                reject('duplicate',lambda: view.add('Other',groups[0],{}))
                alias = Group(groups[0].start,'Basket','Alias',groups[0].body)
                names = {'Basket':name,'Alias':'Counted'}
                reject('authority',lambda: view.add(name,alias,names,False))
                view.add(name,alias,names)
            else:
                view.demand('DisplayRenderable','emitStr','void')
                view.demand('DiagnosticRenderable','emitRepr','void')
                bad = groups[1].body.replace('Price.emit','Tray.emit')
                reject('receiver',lambda: view.add(name,Group(9,name,'DiagnosticRenderable',bad),{}))
                reject('private',lambda: View(name,False).add(name,groups[1],{}))
            assert len(view.parents) == len(view.methods) == 2
            print(order,name,list(view.parents),len(groups),'groups',len(view.methods),'methods')
            (w/(name+'.cod')).write_text(view.lower(representation))
            case(name+order,client.read_text(),'41 41' if name == 'Price' else '41')
    # Exercise the compiler's ordinary receiving view and actual permissions
    # independently of the bounded front end.
    price = (w/'Price.cod').read_text()
    base = 'export data Price { cents:UInt64 }'
    (w/'Core.cod').write_text(base+'\n')
    foreign = price.replace(base,'export import "./Core.cod" Price')
    (w/'Offer.cod').write_text(foreign)
    price_use = (level2/'knowhow/rendering/CheckPrice.cod').read_text()
    case('Foreign',price_use.replace('Price.cod','Offer.cod'),'41 41')
    case('Permission',foreign.replace('export import','import'))
    case('WithoutPermission',foreign.replace('export import','using'),error='this module declaration')
    text = (w/'Tray.cod').read_text()
    (w/'Private.cod').write_text(text.replace('export ',''))
    case('Peek','using "./Private.cod" Tray\n',error='module selection failed')
    duplicate = text+'export const func Tray.size() -> UInt64 { return self.used + 1:UInt64 }\n'
    case('Dup',duplicate)  # Losing control. The ungrouped backend defers the conflict.
    use = (native/'CheckTray.cod').read_text()
    case('TwiceSize',use.replace('Tray.cod','Dup.cod'),error='ambiguous ordinary')
    (w/'Part.cod').write_text(''.join(row for row in text.splitlines(True) if 'Tray.is_empty' not in row))
    use = use.replace('Tray.cod','Part.cod')
    case('Missing',use,error='no such field')
    case('Partial',''.join(row for row in use.splitlines(True) if 't.is_empty' not in row),'41')
    (w/'Counted.cod').write_text((native/'Counted.cod').read_text()+'export const proc Counted.is_empty() -> bool;\n')
    case('BoolRequirement',(native/'CheckTray.cod').read_text(),error='named dotted method definition')
    tariff = (level2/'type-qualified/Tariff.cod').read_text()
    for product, ordered in [('HolidayParcel','Handling, Peak'), ('PeakWithHandling','Peak, Handling')]:
        left,right = ordered.split(', ')
        v = View(product, False)
        for i,parent in enumerate([left,right,left]):
            v.add(product,Group(i,product,parent,''),{})
        assert list(v.parents.items()) == [(left,(product,0)), (right,(product,1))]
        tariff = tariff.replace(ordered+';', ', '.join(v.parents)+';')
    case('Tariff',tariff,'100 130 230 260')
    case('Conflict',(level2/'type-qualified/Opposite.cod').read_text(),error='inconsistent order',blame='Conflict.cod:8:1')
    case('ConcreteStart',tariff.replace('type HolidayParcel <: Handling, Peak;',
        'data HolidayParcel {}\ndata HolidayParcel <: Handling;\ndata HolidayParcel <: Peak;\ndata HolidayParcel <: Handling;'),
        error='type-qualified method')
