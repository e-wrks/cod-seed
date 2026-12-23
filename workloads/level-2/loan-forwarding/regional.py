"""Link each stage's bitcode and observe moves at the actual loan intervals."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLANG = ROOT / '.deps/llvm/bin/clang'
RUNTIME = ROOT / 'build/lib/libcod-runtime.a'


def lexical_loans(seed):
    yield 'HereSpan', (HERE/'HereSpan.cod').read_text(), [17, 42], 0 if seed else 1
    record = (HERE/'HereRecord.cod').read_text()
    for width in (32, 64):
        yield f'HereRecord{width}', record.replace('make region {}',
            f'make region({width}:UInt64 -> ptr_bits) {{}}'), [17, 42], 1
    yield 'LentPair', (HERE/'LentPair.cod').read_text(), [59, 41], 0 if seed else ['large move', 'move']
    yield "LentMove", (HERE/"LentMove.cod").read_text(), [41, 59], 0 if seed else 1
    yield 'LentRange', (HERE/'LentRange.cod').read_text(), [41, 18, 17], 0
    detached = (HERE/'Detached.cod').read_text()
    observed = [41, 73, 0, 41, 59, 41]
    yield 'Detached', detached, observed, 0
    yield 'DetachedAlias', detached.replace('case pending.pop_back() of {',
        'ptr popped:UInt64 in here = pending.pop_back()\n    case popped of {', 1), observed, 0
    for width in (32, 64):
        separate = detached.replace('proc drain', 'region Storage {}\nproc drain').replace(
            '    ref pending', f'    own region r:Storage <- make region({width}:UInt64 -> ptr_bits) {{}}\n    ref pending'
        ).replace('here:QueueStore', 'r:QueueStore')
        for name in ('newest', 'oldest', 'extra'):
            separate = separate.replace(f'{name}:UInt64 in here', f'{name}:UInt64 in r')
        yield f'Detached{width}', separate, observed, 0
    # ParserStorage.read_procedure_symbol lends a record and a separate word.
    mixed = (HERE/'WordRecord.cod').read_text()
    yield 'WordRecord', mixed, [41, 17], 0
    yield 'CaseBody', (HERE/'CaseBody.cod').read_text(), [41], 0
    yield "CaseNested", (HERE/"CaseNested.cod").read_text(), [41], 1
    yield "ArrayFields", (HERE/"ArrayFields.cod").read_text(), [41, 31, 73], 0 if seed else 1
    # The checked compiler replaces CapTable.heads through an imported
    # record. Keep the result, read the field and observe the old array.
    rows = (HERE/'ReplaceRows.cod').read_text()
    yield 'ReplaceRows', rows, [41, 41, 17], 0 if seed else 1
    packed = rows.replace('proc demo', 'region Store {}\nproc demo').replace(
        '    const ref prior', '    own region store:Store <- make region {}\n    const ref prior').replace(
        '17:UInt64)', '17:UInt64) in store').replace('make Table {', 'make Table in store {').replace(
        'make UInt64 {', 'make UInt64 in store {')
    for width in (32, 64):
        region = f'make region({width}:UInt64 -> ptr_bits) {{}}'
        yield f'ReplaceRows{width}', packed.replace('make region {}', region), [41, 41, 17], 1
        if not seed:
            text = (HERE/'StringSlot.cod').read_text()
            yield f'StringSlot{width}', text.replace('make region {}', region), [41], 1
    # Both ways of selecting the same field must follow the live record.
    # The other instance has the same layout and independent storage.
    field = mixed.replace('data Kind {', 'array Growth[UInt64]:UInt8\ndata Kind { before:UInt64,').replace(
        'make Kind {', 'make Kind { before <- 83:UInt64;').replace(
        'val first <- 0:UInt64', '''ref other = make Kind { before <- 89:UInt64; x <- 31:UInt64; y <- true }
    ref first = kind.x
    val second <- 1:UInt64
    assert next(second)''').replace(
        'if (!inspect(kind) || !next(first)) { return }', '''assert inspect(kind)
    assert first == 41:UInt64
    const ref growth = make Growth(1048576:UInt64, 7:UInt8)
    assert growth[1048575:UInt64] == 7:UInt8
    assert next(first)''').replace(
        'behave @print(first)', '''behave @print(first)
    behave @print(kind.before)
    behave @print(other.x)
    behave @print(other.before)''')
    yield 'FieldLoan', field, [17, 17, 83, 31, 89], 1
    yield 'FieldDirect', field.replace('next(first)', 'next(kind.x)'), [17, 17, 83, 31, 89], 1
    # The client may never lend a field itself. inspect still passes
    # item.x across a second call in the module defining Kind.
    imported = field[:field.index('array Growth')] + 'using "./Kind.cod" { Kind, inspect }\n' + (
        field[field.index('array Growth'):field.index('data Kind')] + field[field.index('func next'):])
    yield 'ImportedField', imported, [17, 17, 83, 31, 89], 1
    whole = imported.replace('    ref first = kind.x\n', '').replace('    behave @print(first)\n', '')
    whole = whole[:whole.index('    assert first')] + whole[whole.index('    behave @print(kind.x)'):]
    yield 'ImportedWhole', whole.replace('inspect', 'relay'), [41, 83, 31, 89], 0
    # Move while the inner helper holds just the borrowed field.
    during = imported[:imported.index('    const ref growth')] + imported[imported.index('    assert next(first)'):]
    yield 'InsideFill', during.replace('Kind.cod', 'Growing.cod'), [17, 17, 83, 31, 89], 1
    alias = field.replace('ref first = kind.x', 'ref same = kind\n    ref first = (same).x')
    yield 'FieldAlias', alias, [17, 17, 83, 31, 89], 1
    rebound = field.replace('    assert next(second)', '    ref spare = other.x\n    assert next(second)').replace(
        '    assert next(first)', '    first = spare\n    assert next(first)')
    yield 'FieldRebind', rebound, [41, 17, 83, 17, 89], 1
    indexed = mixed.replace('data Kind', 'array Counts[UInt64]:UInt64\ndata Kind').replace(
        'val first <- 0:UInt64', 'ref counts = make Counts(2:UInt64, 0:UInt64)\n    ref first = counts[0:UInt64]')
    yield 'IndexRecord', indexed, [41, 17], 0
    for name, source in [('WordPair', mixed), ('IndexPair', indexed)]:
        pair = source.replace('item:Kind in S)', 'item:Kind in S, first:UInt64 in S)').replace(
            'item.x <- 41:UInt64', 'item.x <- 41:UInt64\n    first <- 31:UInt64').replace(
            'inspect(kind) || !next(first)', 'inspect(kind, first)')
        yield name, pair, [41, 31], 0
    yield 'LexicalReturn', (HERE.parent/'argument-defaults/LexicalReturn.cod').read_text(), [41, 41, 41], 1
    local = (HERE/'Lexical.cod').read_text()
    relay = ('proc relay(ref a:UInt64 in X, ref b:UInt64 in X) -> void ∀[owner X] {\n'
             '    update(a, b)\n}\n\n')
    forward = local.replace('proc demo', relay+'proc demo').replace('update(rank', 'relay(rank')
    stable = local[:local.index('    const ref growth')] + local[local.index('    output <- 59'):]
    for name, source, moves in [('Local', stable, 0), ('Lexical', local, 1), ('Forward', forward, 1)]:
        yield name, source, [59, 41, 41, 59], moves
    via = local.replace('    update(rank, first)', '    const ref alias = rank\n    const ref another = alias\n'
                        '    update(another, first)')
    yield 'AliasChain', via, [59, 41, 41, 59], 1
    # Move before registration or between registration and callback entry.
    growth = local[local.index('    const ref growth'):local.index('    output <- 59')]
    reads = 'behave @print(output); behave @print(spare)'
    after = local.replace('proc update', 'proc invoke(here body() -> void) -> void { body() }\nproc update')
    after = after.replace('behave @print(output)', 'invoke() {{ '+reads+' }}')
    helper = ('proc invoke(here body() -> void, ref trigger:UInt64 in P) -> void ∀[owner P] {\n'
              +growth.replace(' in O', ' in P')+'    body()\n}\n')
    during = local.replace(growth, '').replace('proc update', helper+'proc update').replace(
        'behave @print(output)', 'invoke(spare) {{ '+reads+' }}')
    # Read the two original slots, then rebind the first in the outline.
    again = during.replace('    body()\n', '    body()\n    body()\n').replace(
        '    output = spare\n', '').replace('    output <- 59', '    spare <- 59').replace(
        reads+' }}', reads+'; (output = spare):void }}\n    behave @print(output)')
    again = again.replace('    body()\n', '    assert trigger == 59:UInt64\n    body()\n', 1)
    saved = during.replace('    body()\n', '    assert trigger == 59:UInt64\n    body()\n    body()\n').replace(
        reads+' }}', reads+'; (output = saved):void }}')
    for name, client, expected in [
        ('HereSaved', saved, [59, 59, 41, 59, 41, 41, 59]),
        ('HereAfter', after, [59, 59, 41, 41, 59]),
        ('HereDuring', during, [59, 59, 41, 41, 59]),
        ('HereReenter', again, [41, 59, 59, 59, 59, 41, 41, 59]),
    ]:
        yield name, client, expected, 1
        for width in (32, 64):
            region = client.replace('array Growth', 'region Store {}\narray Growth').replace(
                '    val rank <- 17:UInt64\n    val first <- 29:UInt64',
                f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}}\n'
                '    const ref rank = make UInt64 in r { 17:UInt64 }\n'
                '    const ref first = make UInt64 in r { 29:UInt64 }')
            yield f'{name}Region{width}', region, expected, 1
    made = local.replace('val first <- 29:UInt64', 'ref first = make UInt64 { 29:UInt64 }')
    yield 'MadeWord', made, [59, 41, 41, 59], 1
    replaced = made.replace('    update(rank, first)', '    const ref held = first\n'
                            '    ref other = make UInt64 { 83:UInt64 }\n    first = other\n'
                            '    update(rank, first)\n    behave @print(held)')
    yield 'MadeRebind', replaced, [59, 41, 29, 41, 59], 1
    initial = """proc initial(ref x:UInt64 in X) -> UInt64 ∀[owner X] {
    const ref larger = make Growth(1048576:UInt64, 7:UInt8) in X
    assert larger[7:UInt64] == 7:UInt8
    return x + 12:UInt64
}

"""
    during = stable.replace('proc demo()', initial+'proc demo()').replace(
        'val first <- 29:UInt64', 'ref first = make UInt64 { initial(rank) }')
    yield 'MadeMove', during, [59, 41, 41, 59], 1
    # The caller's local selection precedes the call that needs the span.
    for name, declaration, expected in [
        ('Earlier', 'const ref local = rank', 41),
        ('Changed', 'ref local = rank; local = first', 59),
        ('Present', 'ptr local:UInt64 = rank', 41),
        ('Absent', 'ptr local:UInt64 = rank; (local = null):void', 0),
    ]:
        selection = ('case local of { null -> 0:UInt64; ref x:const UInt64 -> x }'
                     if declaration.startswith('ptr') else 'local')
        retained = local.replace('    update(rank', f'    {declaration}\n    update(rank').replace(
            '    behave @print(rank)', f'    behave @print({selection})\n    behave @print(rank)')
        yield name, retained, [59, 41, expected, 41, 59], 1
    independent = local.replace('    update(rank', '    val other <- 83:UInt64\n    ref local = rank\n'
                                '    local = other\n    update(rank').replace(
        '    behave @print(rank)', '    behave @print(local)\n    behave @print(rank)')
    yield 'OtherWord', independent, [59, 41, 83, 41, 59], 1
    # Select rank before the rebind. Growth moves it before the write.
    rhs = local[local.index('    output ='):local.index('    output <-')]
    pending = local.replace('= output\n' + rhs, '= output;\n    (output <- {\n' +
                            rhs.rstrip().replace('    ', '        ') + ';\n        41:UInt64\n    }):void\n'
                            '    behave @print(saved)\n    behave @print(output)\n')
    yield 'PendingLexical', pending, [41, 29, 59, 41, 41, 59], 1
    separate = local.replace('spare:UInt64 in O', 'spare:UInt64 in P').replace('owner O]', 'owner O, owner P]')
    separate = separate.replace('    output = spare\n', '').replace('    output <-', '    spare <-').replace(
        'print(output)', 'print(spare)').replace('proc demo', 'region Store {}\nproc demo')
    separate = separate.replace('    val first <- 29:UInt64',
                                '    own region r:Store <- make region {}\n    const ref first = make UInt64 in r { 29:UInt64 }')
    yield 'SeparateOwners', separate, [59, 41, 41, 59], 1


def indexed_rows(seed):
    # NameResolution passes an indexed row and later the whole array.
    # The seed still uses a fixed array in this mixed scope.
    rows = (HERE/'IndexedRow.cod').read_text()
    # GenericBodyChecking lends a product inside an indexed operand.
    # Put a sentinel before it so that using the row start cannot work.
    nested = rows.replace('array Edges[UInt64]:Edge',
                          'data Operand { prefix:UInt64, key:Edge }\narray Edges[UInt64]:Operand')
    nested = nested.replace('make Edge {', 'make Operand { prefix <- 91:UInt64; key <- make Edge {')
    nested = nested.replace('    })', '    } })').replace('].', '].key.')
    nested = nested.replace('edges[select(calls)])', 'edges[select(calls)].key)\n    assert edges[1:UInt64].prefix == 91:UInt64')
    for name, client, field in [('IndexedRow', rows, ''), ('NestedRow', nested, '.key')]:
        trace = [41, 83, 3, 11, 31]
        yield name, client, trace, 0 if seed else 1
        # Select the row inside the relay. The other arrays and the
        # separate failure word remain lexical in the packed controls.
        helper = f"""func relay(edges:Edges in E, i:UInt64) -> void ∀[owner E] {{
    bind(41:UInt64, edges[i]{field})
}}
"""
        via = client.replace('proc main()', helper+'proc main()').replace(
            f'bind(41:UInt64, edges[select(calls)]{field})', 'relay((edges), select(calls))')
        yield name+'Relay', via, trace, 0 if seed else 1
        alone = via[:via.index('    ref done')] + f"""    relay(edges, 1:UInt64)
    behave @print(edges[1:UInt64]{field}.target)
    behave @print(edges[1:UInt64]{field}.declaration)
}}
main();
"""
        # The booter places the initialized array in its owner's span
        # even when there is no sibling array or lent scalar.
        yield name+'Alone', alone, [41, 83], 0 if seed else 1
        for width in (32, 64):
            prefix = ('region Store {}\nproc main() -> void {\n'
                      f'    own region r:Store <- make region({width}:UInt64 -> ptr_bits) {{}}')
            for suffix, form in [('', client), ('Relay', via)]:
                packed = form.replace('proc main() -> void {', prefix).replace(
                    '})\n    ref done', '}) in r\n    ref done', 1)
                yield f'{name}{suffix}{width}', packed, trace, 1
    bounds = 'using "std:exceptions" IndexOutOfBoundsError;\n' + rows[:rows.index('    val calls')] + """    val calls <- 2:UInt64
    try {
        bind(41:UInt64, edges[select(calls)])
    } catch (err:const IndexOutOfBoundsError) {
        behave @print(calls)
        behave @print(edges[1:UInt64].target)
    }
}
main();
"""
    yield 'IndexedBounds', bounds, [3, 11], 0


def saved_loans(seed):
    function = (HERE/'LendFunction.cod').read_text()
    yield 'LendFunction', function, [43, 43], 1
    yield 'LendProcedure', function.replace('func grow', 'proc grow'), [43, 43], 1
    value = function.replace('-> void ∀', '-> UInt64 ∀').replace('):void', '):void\n    return x')
    yield 'LendValue', value.replace('grow_word(rank)', 'behave @print(grow_word(rank))'), [43]*3, 1
    forward = 'proc forward(ref v:UInt64 in O) -> void ∀[owner O] { grow_word(v) }\n'
    relay = function.replace('proc demo', forward + 'proc demo').replace(
        '    const ref kept = rank\n', '').replace('grow_word(rank)', 'forward(rank)').replace('print(kept)', 'print(rank)')
    yield 'LendForward', relay, [43, 43], 1

    lexical = (HERE/'Lexical.cod').read_text()
    before = lexical[:lexical.index('    const ref saved')] + '    ptr c:UInt64 in O = output\n'
    after = """    case c of {
        null -> { behave @print(91:UInt64) }
        ref v:const UInt64 in O -> { behave @print(v) }
    }""" + lexical[lexical.index('\n}\n\nproc demo'):]
    yield 'CaseWord', before + after, [17, 17, 29], 0
    yield 'CaseNull', before.replace('= output', '= null') + after, [91, 17, 29], 0
    change = lexical[lexical.index('    output = spare'):lexical.index('    saved <-')]
    yield 'CaseSaved', before + change + after, [17, 17, 59], 1

    pick = (HERE/'PickWord.cod').read_text()
    grow = function[function.index('func grow_word'):function.index('proc demo')]
    clean = pick[:pick.index('func pick')] + grow + """proc pick(ref x:UInt64 in O) -> ref UInt64 in O ∀[owner O] {
    defer grow_word(x);
    return x
}
""" + pick[pick.index('proc demo'):]
    nullable = (HERE/'SavedField.cod').read_text()
    writes = 'behave @print(saved); (saved <- 42:UInt64):void'
    saved = nullable.replace('ptr saved:UInt64 in G', 'const ref saved')
    saved = saved[:saved.index('    case saved')] + '    ' + writes + saved[saved.index('\n}\nproc main'):]
    for width in (32, 64):
        region = f'make region({width}:UInt64 -> ptr_bits) {{}}'
        for name, source, expected in (
            ('PickWord', pick, [43, 47]), ('PickCleanup', clean, [43, 47]),
            ('SavedField', nullable, [17, 42]), ('SavedNull', nullable.replace('= item.tag', '= null'), [91, 17]),
            ('SavedRef', saved, [17, 42]), ('SavedMutable', saved.replace('const ref saved', 'ref saved'), [17, 42]),
            ('SavedCapture', saved.replace(writes, 'invoke() {{ ' + writes + ' }}'), [17, 42]),
        ):
            yield f'{name}{width}', source.replace('make region {}', region), expected, 1
    for name, source in [('Nullable', nullable), ('Required', saved)]:
        local = source.replace('    own region g:Store <- make region {}\n', '').replace(' in g {', ' {')
        yield f'SavedLexical{name}', local, [17, 42], 1 if seed else 0

    # An inline field and an indexed element have different locators under G.
    box = (HERE/'HereRecord.cod').read_text().replace('saved = item', 'saved = item.tag').replace(
        'invoke() {{ read(saved) }}', writes).replace('@print(items[0])', '@print(box.tag)\n    behave @print(items[0])')
    yield 'SavedEdgeField', box, [17, 42, 7], 1
    yield 'SavedEdgeCapture', box.replace(writes, 'invoke() {{ ' + writes + ' }}'), [17, 42, 7], 1
    mutable = box.replace('const ref saved', 'ref saved')
    yield 'SavedEdgeMutable', mutable, [17, 42, 7], 1
    for name, source, target, expected in (
        ('ToIndex', 'item.tag', 'item.slots[0]', [7, 17, 42]),
        ('ToField', 'item.slots[0]', 'item.tag', [17, 42, 7]),
    ):
        yield name, mutable.replace('saved = item.tag', f'saved = {source}\n    saved = {target}'), expected, 1


def prepared_inputs(seed):
    yield 'Guard', (HERE/'Guard.cod').read_text(), [17], 0
    field = (HERE/'FieldFlag.cod').read_text()
    yield 'FieldFlag', field, [17, 29, 41], 1
    for width in (32, 64):
        placed = field.replace('proc test', 'region R {}\nproc test').replace(
            '    ref report', f'    own region r:R <- make region({width}:UInt64 -> ptr_bits) {{}}\n    ref report')
        yield f'FieldFlag{width}', placed.replace('make Report {', 'make Report in r {'), [17, 29, 41], 1
    flags = (HERE/'Flags.cod').read_text()
    yield 'Flags', flags, [17], 1
    yield 'FlagsVal', flags.replace('ref readonly = make bool { false }', 'val readonly <- false').replace(
        'ref loan = make bool { true }', 'val loan <- true'), [17], 1
    for kind, high in [('UInt8', '255'), ('UInt32', '4294967295')]:
        cells = flags.replace('bool', kind).replace('false', '0:'+kind).replace('true', high+':'+kind)
        yield 'Flags'+kind, cells.replace('loan <- !access', 'loan <- 7:'+kind).replace(
            'readonly && !loan', f'readonly == {high}:{kind} && loan == 7:{kind}'), [17], 1
    live = (HERE/'LentCapture.cod').read_text()
    yield 'LentCapture', live, [17, 41, 41], 1
    frozen = live.replace('    visit(() => {{ behave @print(past)',
                          '    val frozen <- past\n    visit(() => {{ behave @print(frozen)')
    yield 'SnapshotCapture', frozen, [17, 17, 41], 1
    prior = (HERE/'Prior.cod').read_text()
    yield 'Prior', prior, [17, 17], 0
    yield 'Material', prior.replace('prior = past', 'prior = 37:UInt64'), [37, 37], 0
    yield 'LiveWrite', prior.replace('behave @print(prior) }}', '(past <- 42:UInt64):void }}'), [42], 0
    later = prior.replace('    const ref prior = past\n', '').replace('@print(prior) }}', '@print(past) }}')
    yield 'LaterLoan', later.replace('    behave @print(prior)', '    const ref prior = past\n    behave @print(prior)'), [17, 17], 0
    yield 'Split', (HERE/'Split.cod').read_text(), [29, 3], 1
    shared = (HERE.parent/'argument-defaults/SharedLoan.cod').read_text()
    yield 'SharedLoan', shared, [3141, 3141, 41, 41], 4
    yield 'SharedNull', shared.replace('if (nullable) return case borrow(first -> a,',
        'ptr missing:UInt64 in input = null; if (nullable) return case borrow(missing -> a,'), [3141, 3141, 2, 2], 4
    yield 'SharedSaved', shared.replace('    const ref growth', '    defer { current = other }\n    const ref growth').replace(
        '    return other', '    return current'), [4141, 4141, 41, 41], 4
    yield 'SharedEdited', shared.replace('    const ref growth',
        '    defer { current <- 43:UInt64 }\n    const ref growth'), [3143, 3143, 43, 43], 4

    prepared = (HERE/'SupplierCall.cod').read_text()
    for name, client in [('Local', prepared), ('Regional', prepared.replace(
            'val rank <- 17:UInt64\n    val first <- 29:UInt64',
            'own region store:Store <- make region {}\n'
            '    ref rank = make UInt64 in store { 17:UInt64 }\n'
            '    ref first = make UInt64 in store { 29:UInt64 }'))]:
        yield 'Registered'+name, client, [17, 17, 59], 1
        block = client.replace('defer show(a);', 'defer { show(a) }')
        yield 'RegisteredBlock'+name, block, [59, 17, 59], 1
        yield 'BothTargets'+name, client.replace('a = b', 'a = b\n    invoke() { defer show(a); }'), [59, 17, 17, 59], 1
        yield 'EditedTarget'+name, client.replace('a = b', 'a <- 18:UInt64\n    a = b'), [18, 18, 59], 1
        if seed:
            local = 'proc invoke(here body() -> void) -> void { body() }'
            imported = 'using "./Invoke.cod" invoke;'
            yield 'ImportedCall'+name, client.replace(local, imported), [17, 17, 59], 1
            yield 'ImportedBlock'+name, block.replace(local, imported), [59, 17, 59], 1
        yield 'Ordinary'+name, client.replace('invoke() { defer show(a); }', 'defer show(a);'), [17, 17, 59], 1
    if seed:
        yield 'LaterText', (HERE/'LaterText.cod').read_text(), [2, 3], 1

    client = (HERE/'SmallField.cod').read_text()
    growth = client[client.index('    const ref more'):client.index('    return anchor')]
    call = 'behave @print(read(left.x, grow(anchor.x)))'
    method = next(line for line in client.splitlines() if line.startswith('func read'))
    for width in (32, 64):
        tiny = client.replace('make region {}', f'make region({width}:UInt64 -> ptr_bits) {{}}')
        for kind in ('UInt8', 'UInt32'):
            row = tiny.replace('x:UInt8', 'x:'+kind).replace('2:UInt8', '2:'+kind).replace('a:const UInt8', 'a:const '+kind)
            yield kind+str(width), row, [23], 1
            ptr = row.replace('a:const', 'ptr a:const').replace(
                'return a:UInt64 * 10 + b', 'return case a of { null -> 91; ref n:const '+kind+' in A -> n:UInt64 * 10 + b }')
            yield f'Present{kind}{width}', ptr, [23], 1
            yield f'Absent{kind}{width}', ptr.replace(call,
                f'ptr empty:{kind} in store = null;\n    behave @print(read(empty, grow(anchor.x)))'), [91], 1
            write = row.replace('a:const ', 'a:').replace('return a:UInt64 * 10 + b', f'a <- b:{kind}; return a:UInt64')
            yield f'Write{kind}{width}', write.replace(call,
                'assert read(left.x, grow(anchor.x)) == 3\n    assert left.pad == 11:UInt8\n    behave @print(left.x:UInt64)'), [3], 1
        forward = 'func relay(a:const UInt8 in X, anchor:UInt64 in O) -> UInt64 ∀[const owner X, owner O] { return read(a, grow(anchor)) }'
        yield f'Forward{width}', tiny.replace('proc test', forward+'\nproc test').replace(
            'read(left.x, grow(anchor.x))', 'relay(left.x, anchor.x)'), [23], 1
        labels = tiny.replace('a:const UInt8 in A, b:UInt64', 'b:UInt64, a:const UInt8 in A')
        yield f'Labels{width}', labels.replace('left.x, grow(anchor.x)', 'left.x -> a, grow(anchor.x) -> b'), [23], 1
        flag = tiny.replace('x:UInt8', 'x:bool').replace('a:const UInt8', 'a:const bool').replace(
            '2:UInt8', 'true').replace('a:UInt64 * 10 + b', 'if (a) { 20 + b } else { b }')
        yield f'Boolean{width}', flag, [23], 1
        deferred = tiny.replace(method, 'proc read(a:const UInt8 in A, b:UInt64) -> void ∀[const owner A] { behave @print(a:UInt64 * 10 + b) }')
        yield f'Deferred{width}', deferred.replace(call, 'defer read(left.x, 3);\n    assert grow(anchor.x) == 3'), [23], 1
        inside = tiny.replace('const owner A', 'owner A').replace('a:const UInt8', 'a:UInt8').replace('return a:UInt64', '\n'+growth.replace(' in O', ' in A')+'    return a:UInt64')
        yield f'AfterEntry{width}', inside.replace('grow(anchor.x)', '3'), [23], 1
        box = tiny.replace(method, 'proc read(here visit(n:UInt64) -> void, a:const Box in A, b:UInt64) -> void ∀[const owner A] { visit(a.x * 10 + b) }').replace(
            'make Tiny in store { pad <- 11:UInt8; x <- 2:UInt8 }', 'make Box in store { x <- 2 }').replace(
            call, 'read(left, grow(anchor.x)) (n) => { behave @print(n) }')
        yield f'Box{width}', box, [23], 1
        yield f'BoxInside{width}', box.replace('const owner A', 'owner A').replace('a:const Box', 'a:Box').replace(
            ' visit(a.x', '\n'+growth.replace(' in O', ' in A')+'    visit(a.x').replace('grow(anchor.x)', '3'), [23], 1
        yield f'Numbers{width}', box.replace('data Tiny { pad:UInt8, x:UInt8 }','array Numbers[UInt64]:UInt64').replace(
            'a:const Box','a:const Numbers').replace('a.x *','a[0] *').replace(
            'make Box in store { x <- 2 }','make Numbers(1, 2) in store'), [23], 1


def cases(seed):
    yield from prepared_inputs(seed)
    yield from saved_loans(seed)
    if seed:
        yield "SavedRoot", (HERE/"SavedRoot.cod").read_text(), [73, 41, 41, 53], 0
    yield from indexed_rows(seed)
    yield from lexical_loans(seed)
    move = (HERE/'Move.cod').read_text()
    yield 'Move', move, [41, 41, 17, 17], 2
    relay = ('proc relay(ref a:UInt64 in X, ref b:UInt64 in Y) -> void forall[const owner X, owner Y] {\n'
             '    update(a, b)\n}\n')
    yield 'Relay', move.replace('proc trial', relay+'proc trial').replace(
        'update(row.rank,', 'relay(row.rank,'), [41, 41, 17, 17], 2
    show = (HERE/'Prepared.cod').read_text()
    growth = show[show.index('    const ref g'):show.index('    row.rank <-')]
    grow = ('proc grow(ref m:UInt64 in G) -> UInt64 forall[owner G] {\n'
            + growth.replace(' in r;', ' in G;') + '    return 12:UInt64\n}\n')
    # The source can move the loan after the receiving procedure has
    # selected the destination. Keep Move's failed-growth observations.
    update = move[:move.index('    const ref growth')] + '    (output <- grow(last)):void\n}\n'
    update = update.replace('proc update', grow.replace('12:UInt64', '41:UInt64') + 'proc update')
    update += move[move.index('proc trial'):]
    yield 'WordDestination', update, [41, 41, 17, 17], 2
    transfer = '(output <- grow(last)):void'
    yield 'LocalFirst', update.replace(transfer, 'val n <- grow(last); (output <- n):void'), [41, 41, 17, 17], 2
    # A failed input cancels the transfer but keeps its own earlier write.
    changed = update.replace('const owner A, owner V', 'owner A, owner V').replace(
        'grow(last)', 'grow(output)').replace('    const ref g =', '    m <- 23:UInt64; const ref g =')
    yield 'InputWrite', changed, [41, 41, 23, 23], 2
    # Rebinding the formal changes its next use, but the pending write
    # still belongs to rank. The trial also checks both neighbours.
    rebound = update.replace('ref output:UInt64 in A,', 'ref output:UInt64 in A, ref spare:UInt64 in A,').replace(
        'update(row.rank, row.last)', 'update(row.rank, row.first, row.last)').replace(
        transfer, '(output <- { output = spare; grow(last) }):void; assert output == 29:UInt64')
    yield 'RebindInput', rebound, [41, 41, 17, 17], 2
    isolated = rebound.replace('(output <- { output = spare; grow(last) }):void;', 'output = spare; grow(last):void;')
    yield 'RebindRead', isolated, [17] * 4, 2
    # Keep the earlier selection live through a distinct binding. Rebinding
    # output changes the next read, while the original target remains rank.
    saved = rebound.replace('    (output <-', '    const ref prior:UInt64 in A = output; (output <-').replace(
        'assert output == 29:UInt64', 'assert output == 29:UInt64; assert prior == 41:UInt64')
    yield 'RebindSaved', saved, [41, 41, 17, 17], 2
    if not seed:
        observe = 'const ref viewed = {}; output <- 45:UInt64; behave @print(viewed)'
        yield 'Live', update.replace(transfer, observe.format('output <- grow(last)')), [45, 45] * 2 + [17, 17], 2
        yield 'Snapshot', update.replace(transfer, observe.format('(output <- grow(last))')), [41, 45] * 2 + [17, 17], 2
        pick = '''proc pick(ref x:UInt64 in A) -> ref UInt64 in A forall[const owner A] {
    behave @print(1:UInt64)
    return x
}
'''
        traced = update.replace('proc update', pick + 'proc update').replace(
            'output <- grow(last)', 'pick(output) <- grow(last)').replace(
            '    const ref g =', '    behave @print(2:UInt64)\n    const ref g =')
        yield 'PickOnce', traced, [1, 2, 41] * 2 + [1, 2, 17] * 2, 2
        yield 'Augmented', changed.replace('output <- grow', 'output <-:+ grow'), [58, 58, 23, 23], 2
    field = update.replace('output:UInt64', 'output:Row').replace(
        '(output <-', '(output.rank <-').replace('update(row.rank,', 'update(row,')
    yield 'FieldDestination', field, [41, 41, 17, 17], 2
    call = 'defer show(row.rank,row.rank);'
    write = 'row.rank <- 47:UInt64;'
    replace = 'row = make Row in r { rank <- 79:UInt64 };'
    for width in (32, 64):
        base = show.replace('demo(64:', f'demo({width}:')
        yield f'Prepared{width}', base, [9, 17, 47], 1
        yield f'Stable{width}', base.replace(growth, ''), [9, 17, 47], 0
        yield f'Block{width}', base.replace(call, 'defer { show(row.rank,row.rank) };'), [9, 47, 47], 1
        lexical = 'val n <- 59:UInt64; show(n, n);'
        yield f'Mixed{width}', base.replace(call, lexical+'\n    '+call), [59, 59, 9, 17, 47], 1
        rebound = base.replace(write, write+'\n    '+replace)
        yield f'Rebind{width}', rebound, [9, 17, 47], 1
        record = rebound.replace('live:const UInt64', 'live:const Row').replace(
            '@print(live)', '@print(live.rank)').replace('row.rank,row.rank', 'row.rank,row')
        yield f'Record{width}', record, [9, 17, 47], 1

        later = base.replace(growth, '').replace('proc demo', grow+'proc demo')
        later = later.replace('rank:UInt64 }', 'rank:UInt64, mark:UInt64 }').replace(
            'rank <- 17:UInt64 }', 'rank <- 17:UInt64; mark <- 11:UInt64 }')
        later = later.replace('in A)', 'in A, c:UInt64)').replace('@print(live)', '@print(live)\n    behave @print(c)')
        direct = 'show(row.rank, row.rank, grow(row.mark));'
        early = 'show(grow(row.mark) -> c, row.rank -> saved, row.rank -> live);'
        yield f'Later{width}', later.replace(call, direct), [17, 17, 12, 9], 1
        yield f'Early{width}', later.replace(call, early), [17, 17, 12, 9], 1
        yield f'DeferredLater{width}', later.replace(call, 'defer '+direct), [9, 17, 47, 12], 1
        # Write the live field in grow itself to make preparation order visible.
        changed = later.replace('return 12:UInt64', 'm <- 23:UInt64; return 12:UInt64')
        yield f'SavedFirst{width}', changed.replace(call, direct.replace('row.mark', 'row.rank')), [17, 23, 12, 9], 1
        yield f'GrowFirst{width}', changed.replace(call, early.replace('row.mark', 'row.rank')), [23, 23, 12, 9], 1

        limited = 'using "std:exceptions" RegionCapacityExceededError\n' + later.replace(
            'width -> ptr_bits', 'width -> ptr_bits, 128:UInt64 -> max_backing_size')
        failed = ('try { defer ' + direct + ' } catch (err:const RegionCapacityExceededError) { '
                  'behave @print(row.rank) };')
        yield f'FailedRegistration{width}', limited.replace(call, failed), [17, 9], 0


def verify(tool, workload=None):
    driver = Path(tool).resolve()
    seed = driver.name == 'cod-seed'
    with TemporaryDirectory() as tmp:
        home = Path(tmp)
        (home/'.cod/packages').mkdir(parents=True)
        source = home/'__main__.cod'
        (home/'Arms.cod').write_bytes((HERE/'Arms.cod').read_bytes())
        (home/'Invoke.cod').write_bytes((HERE/'Invoke.cod').read_bytes())
        (home/'Table.cod').write_bytes((HERE/'Table.cod').read_bytes())
        kind = (HERE/'Kind.cod').read_text()
        (home/'Kind.cod').write_text(kind)
        (home/'Growing.cod').write_text(kind.replace('func fill', 'array Growth[UInt64]:UInt8\nfunc fill').replace(
            '    value <-', '''    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in S
    assert growth[1048575:UInt64] == 7:UInt8
    value <-'''))
        (home/'Loans.cod').write_bytes((HERE.parent/'argument-defaults/Loans.cod').read_bytes())
        observer = ROOT/'workloads/level-3/fixity-expressions/observe_move.c'
        run([CLANG, '-DTRACE_MOVES', '-c', observer, '-o', 'move.o'], cwd=tmp, check=True)
        for name, client, expected, moves in (workload or cases)(seed):
            source.write_text(client)
            if seed or not name.startswith('Record'):
                run([driver, '--check-declarations', source], cwd=tmp, check=True)
            command = ['--translate', source, '--emit-bc'] if seed else ['--emit-bc', source]
            run([driver, *command, 'client.bc'], cwd=tmp, check=True)
            run([CLANG, '-O1', 'client.bc', RUNTIME, '-Wl,--wrap=mremap', 'move.o',
                 '-o', 'client'], cwd=tmp, check=True)
            result = run([home/'client'], cwd=tmp, capture_output=True, text=True, timeout=20)
            assert result.returncode == 0, (name, result)
            assert result.stdout.split() == list(map(str, expected)), (name, result)
            trace = ['large move'] * moves if isinstance(moves, int) else moves
            assert result.stderr.splitlines() == trace, (name, result)
            print(name, *expected, 'moves', len(trace))


if __name__ == '__main__':
    for tool in sys.argv[1:] or ['build/bin/cod-seed', 'build/bin/cod-booter', 'build/checked/bin/cod-booter']:
        print(tool)
        verify(tool)
