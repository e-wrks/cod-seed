#!/usr/bin/env bash
# Run from the seed root with the cod-effects Git objects at ad900fb.
set -euo pipefail
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
git -C "${1:-../cod-effects}" archive ad900fb20c4b99886262b19017240637fa096fec papers/examples/OsOP.hs | tar -xC "$work"
cd "$work"
src=papers/examples/OsOP.hs
runghc -Wall -Werror "$src" > actual
diff -u - actual <<'OUT'
ordinary (True,[10,20])
gate (True,[10,20,30])
token (False,[10])
retry (False,[40,10])
gate pairs (True,[10,20,20,30])
token pairs (False,[10])
bound gates (True,[10,20,30])
bound tokens (False,[10])
mapped (0,[10])
OUT
cat actual
for expr in 'gates <|> Token c' 'tokens <|> Gate c' 'Gate a <|> Token c' \
    'invoke gates <|> Gate c' 'a <|> c' 'start <|> start' 'mapped <|> Token c' \
    '(fromEnum <$> gates) <|> (fromEnum <$> gates)'; do
    { cat "$src"; echo; echo "    invoke ($expr) >> pure ()"; } > Bad.hs
    if ghc -v0 -fno-code Bad.hs > log 2>&1; then echo "accepted $expr"; exit 1; fi
    grep -Eq 'No instance|match type|functional dependenc' log || { cat log; exit 1; }
    echo "rejected $expr"
done
