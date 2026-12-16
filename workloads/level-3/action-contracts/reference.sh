#!/usr/bin/env bash
# Run from the seed root with the cod-effects Git objects at ffc03b6 and 2e54efc.
set -euo pipefail
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
git -C "${1:-../cod-effects}" archive ffc03b6610fa2ac4544620acd67891a650830b93 papers/examples/OsOP.hs | tar -xC "$work"
git -C "${1:-../cod-effects}" archive 2e54efc3c88b3b087df3ac5ecffadfd26038121d papers/examples/CommittedBind.hs | tar -xC "$work"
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
(Committed,"ar",(Right 'r',2,[(10,0),(20,1)]))
(Committed,"bb",(Left Reject,0,[(10,0),(30,0)]))
(Committed,"ab",(Left Reject,1,[(10,0),(20,1)]))
(Blind,"ab",(Left Reject,1,[(10,0),(20,1),(30,1)]))
(Attempt,"ab",(Right 'a',1,[(10,0),(20,1),(30,0)]))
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
runghc -package=megaparsec-9.8.3 papers/examples/CommittedBind.hs
