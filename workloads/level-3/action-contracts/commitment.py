"""Use the same session, control operators and action factories as 6407c8d."""
from pathlib import Path

here = Path(__file__).resolve().parent
prior = here.parent / 'action-capabilities/native'


def program():
    text = (here.parent / 'action-receivers/Grouping.cod').read_text()
    base = text.split('proc p()')[0] + text[text.index('func only_token'):text.index('proc nested')]
    choice = text[text.index('data Choice'):text.index('region Rules')]
    choice = choice.replace('data Choice[owner G] {', 'data Choice[owner G] <: Reading {')
    choice = choice.replace('bool] from', 'bool] on Reading from')
    sequence = (prior / 'Sequence.cod').read_text()
    # Three digits per visit. Last digit records the entry offset.
    sequence = sequence.replace('100:UInt64 + n;', '1000:UInt64 + n * 10:UInt64 + @input_rule.run.state.offset;')
    sequence = sequence.replace('100:UInt64 + 20:UInt64;', '1000:UInt64 + 200:UInt64 + @input_rule.run.state.offset;')
    sequence = sequence.replace('@input_rule.visits <- 40:UInt64;', '')
    tried = (prior / 'Commit.cod').read_text().split('proc trial')[0]
    return base + sequence + choice + tried + (here / 'native/Observe.cod').read_text()


if __name__ == '__main__':
    print(program())
