#!/bin/bash
set -euo pipefail
src=$(realpath "$(dirname "$0")")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
cd "$tmp"
opts=(-v0 -package megaparsec-9.8.3 -O0 -fomit-interface-pragmas -i -i. -odir . -hidir .)
for name in Contracts Twice Producer Client; do
    ghc "${opts[@]}" -c "$src/$name.hs" -o "$name.o"
done
ghc "${opts[@]}" ./*.o -o observe
./observe
wc -c *.o
reject() {
    cat > Bad.hs <<END
{-# LANGUAGE TypeFamilies #-}
module Bad where
import Prelude hiding (Monad, (>>=), pure)
import Contracts
import Producer
import Twice
gate = predicate (return False)
$2
END
    if ghc "${opts[@]}" -fforce-recomp -c Bad.hs >log 2>&1; then echo "accepted $1"; exit 1; fi
    grep -Eq "match type|No instance|superclass|deduce|Ambiguous type" log || { cat log; exit 1; }
    echo "rejected $1"
}
reject PredicateInt 'x = gate >>= liftStep fromEnum
bad = x <|> x'
reject Mixed 'bad = gate <|> supply False'
reject Reverse 'bad = supply True <|> gate'
reject Unused 'bad n = if n then gate else supply False'
reject Lost 'bad = invoke (supply False) <|> gate'
reject NoReverse 'bad = attempt gate'
reject NoPrerequisite 'data New
instance Parser New where attempt = id'
reject NoChoice 'bad :: Monad m => Job m Bool -> Job m Bool
bad x = twice x pure pure <|> x'
reject WrongResult 'bad :: Job Reading Bool
bad = twice (supply True) pure (liftStep fromEnum)'
reject UniversalPredicate 'bad :: Job Gate a -> Job Gate a
bad x = x <|> x'
