#!/bin/bash
# GHC builds a separate prototype. Restrict downstream compilation to .hi files.
set -euo pipefail
src=$(realpath "$(dirname "$0")")
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
for design in NOMINAL EXTERNAL BRIDGE; do
    mkdir "$work/$design"
    cd "$work/$design"
    echo "$design"
    opts=(-package megaparsec-9.8.3 -v0 -O0 -fomit-interface-pragmas -i -i. "-D$design")
    for name in MonadChoice ForeignLeaf Pcl Producer Broad Main; do
        ghc "${opts[@]}" -c "$src/$name.hs" -odir . -hidir .
    done
    objs=(MonadChoice.o ForeignLeaf.o Pcl.o Producer.o Broad.o Main.o)
    ghc "${opts[@]}" "${objs[@]}" -o run
    ./run
    reject() {
        if ghc "${opts[@]}" -c "$1.hs" >out 2>&1; then echo "unexpected pass $1"; exit 1; fi
        grep -Eq "$2" out || { cat out; exit 1; }
        echo "rejected $1"
    }
    negative() {
        printf '%s\n' "module $1 where" 'import Pcl' 'import Producer' 'x = rule False' "$2" > "$1.hs"
        reject "$1" "$3"
    }
    negative Erased 'bad = opaque False <|> x' 'No instance for|Could not deduce'
    negative Mixed 'bad = Predicate (pure False) <|> x' 'No instance for|Could not deduce'
    negative Wrong 'bad = mapRule fromEnum x <|> x' 'match type|dependencies|No instance'
    negative Lost 'bad = erase (x <|> x) <|> x' 'No instance for|Could not deduce'
    if [[ $design == NOMINAL ]]; then
        negative Missing 'bad = Third (pure True :: Run Bool) <|> x' 'No instance for'
    elif [[ $design == BRIDGE ]]; then
        cp "$src/Overlap.hs" .
        reject Overlap 'Overlapping instances'
    fi
    wc -c "${objs[@]}"
done
cd "$work"
ghc -v0 -O0 -outputdir "$work" "$src/Conditions.hs" -o conditions
./conditions
