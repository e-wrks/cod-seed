#!/bin/bash
# Compare just the caller and provider text. Keep later source offsets stable.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
tool=$(realpath "$1")
prior=$(realpath "$2")
scratch=$(mktemp -d)
trap 'rm -r -- "$scratch"' EXIT
cd "$scratch"
cp "$here/Fees.cod" .
python3 - "$here/Run.cod" > inferred <<'END'
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text()
clause = ' where [red -> L,blue -> U]'
assert source.count(clause) == 1
sys.stdout.write(source.replace(clause, ' ' * len(clause)))
END
test "$(wc -c < inferred)" = "$(wc -c < "$here/Run.cod")"
cp inferred Run.cod
"$prior" Run.cod before.o
"$tool" Run.cod after.o
cp "$here/Run.cod" Run.cod
"$tool" Run.cod explicit.o
for obj in before after explicit; do
    objcopy --dump-section ".text=$obj.text" "$obj.o"
done
wc -c ./*.text
cmp after.text before.text
cmp after.text explicit.text
