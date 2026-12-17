"""Apply c8775a6 to the private input trees. Three hunks have different context."""
from pathlib import Path
import subprocess

path = Path(__file__).resolve().parent.parent / 'generic-declaration-migration/readers.patch'
patch = path.read_text()
for original, private in [
    ('     }\n     result_kind(form.result_kind, form.result_owner, form.at);',
     '       } while (take("|"));\n     }'),
    ('!parse_invocation_effect_clauses(source, tokens, nodes, result, past)',
     '!parse_invocation_effect_clauses(source, tokens, nodes, result, past, allow_incoming && !action_result)'),
    ('             return\n         }\n     };\n-    if (result.next < past && where_word',
     '         environment <- result.root;\n         (result.root <- head):void\n     };\n-    if (result.next < past && where_word'),
]:
    assert patch.count(original) == 1, original
    patch = patch.replace(original, private)
subprocess.run(['patch', '-s', '--batch', '--fuzz=0', '--no-backup-if-mismatch', '-p1'],
               input=patch, text=True, check=True)

def edit(path, old, new):
    file = Path(path)
    text = file.read_text()
    assert text.count(old) == 1, old
    file.write_text(text.replace(old, new))

edit('seed/lang_syntax.hh', 'if (take("where")) generic_clause(*form);',
     'if (take_declaration_clause()) generic_clause(*form);')
reader = 'booter/cod/syntax/ParserInput.cod'
edit(reader, 'view_word, where_word,', 'view_word, universal, where_word,')
edit(reader, '    if (result.next < past && where_word(source,tokens[result.next])) {',
     '''    if (result.next < past && where_word(source,tokens[result.next])) {
        result.diagnostic <- 180:UInt8; return false
    };
    if (result.next < past && universal(source,tokens[result.next])) {''')
p = Path('booter/native/command_diagnostics.c')
p.write_text(p.read_text().replace("factory's outer where clause", "factory's outer generic clause"))
# No call suffixes in these pinned compiler or library modules.
for path in Path('booter').rglob('*.cod'):
    source = path.read_text()
    if 'where [' in source:
        path.write_text(source.replace('where [', '∀['))
