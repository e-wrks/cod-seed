#!/bin/bash
# Reuse only the three presentations and evidence carriers from b27eb80.
set -euo pipefail
src=$(realpath "$(dirname "$0")")
prior=$(realpath "$src/../../capability-selection/host")
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
for design in NOMINAL EXTERNAL BRIDGE; do
    echo "$design"
    mkdir "$work/$design"
    cd "$work/$design"
    opts=(-package megaparsec-9.8.3 -v0 -O0 -fomit-interface-pragmas -i -i. "-D$design")
    for name in MonadChoice ForeignLeaf Pcl; do
        ghc "${opts[@]}" -c "$prior/$name.hs" -odir . -hidir .
    done
    for name in Operations Twice Family Factory Main; do
        ghc "${opts[@]}" -c "$src/$name.hs" -odir . -hidir .
    done
    # One client object uses the public wrapper and the existential package.
    ghc "${opts[@]}" ./*.o -o observe
    ./observe
    wc -c *.o
    ghc "${opts[@]}" -package ghc-heap -main-is Carrier -c "$src/Carrier.hs" -odir . -hidir .
    ghc "${opts[@]}" -package ghc-heap -main-is Carrier -o carriers Carrier.o Factory.o Family.o Operations.o Twice.o Pcl.o ForeignLeaf.o MonadChoice.o
    ./carriers
    reject() {
        if ghc "${opts[@]}" -c "$1.hs" >log 2>&1; then echo "accepted $1"; exit 1; fi
        grep -Eq "$2" log || { cat log; exit 1; }
        echo "rejected $1"
    }
    negative() {
        cat > "$1.hs" <<EOF
module $1 where
import Prelude hiding (Monad, (>>=), pure)
import Family
import Factory
import Twice
import Data.IORef
import Data.Coerce
x = wrapped False
$2
EOF
        reject "$1" "${3:-No instance|match type|functional dependenc}"
    }
    negative Mixed 'bad = flag <|> x'
    negative Opposite 'bad = x <|> flag'
    negative WrongType 'bad = mapped <|> x'
    negative Unused 'bad n = if n then x else flag'
    negative WrongBranch 'bad :: Bool -> Action Parsing Run Bool
bad n = if n then x else flag'
    negative WrongSlot 'bad = do slot <- newIORef x; writeIORef slot flag'
    negative OrdinaryOnly 'bad = observation x'
    negative Lost 'bad = observation (forget x) <|> x'
    negative LostBoth 'bad = forget x <|> forget x'
    negative Raw 'bad = invoke x <|> invoke x'
    negative NoIntegerChoice 'n = select flag (pure . fromEnum)
bad = n <|> n'
    negative NoUnitPolicy 'bad = pure True <|> pure False' 'Ambiguous type variable'
    negative NoCoercion 'bad = coerce flag :: Action Parsing Run Bool' 'match type'
    cp "$src/Conflict.hs" .
    reject Conflict 'conflict between instance declarations|conflict.*dependencies|dependency conflict'
    if [[ $design == BRIDGE ]]; then
        cp "$prior/Overlap.hs" .
        reject Overlap 'Overlapping instances'
    fi
done
