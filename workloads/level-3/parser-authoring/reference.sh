#!/bin/bash
# Reuse the original authoring edits at their exact parent.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
author=$here/../transfer-manifest/authoring
out=${1:?empty reference directory}
mkdir "$out"
git show 16e6c8ef4ef45ce07109890c087a9f0ba60be8ce:workloads/level-3/transfer-manifest/Reference.hs > "$out/Reference.hs"
cd "$out"
cp Reference.hs base.hs
for edit in limits copy reorder; do
    awk '/^--- / { keep = $2 == "a/Reference.hs" } keep' "$author/$edit.diff" |
        patch -s --fuzz=0 -p1
    cp Reference.hs "$edit.hs"
done
sed 's/inlineFrame first <|> frameReference first/frameReference first <|> inlineFrame first/' copy.hs > reverse.hs
sed 's/inlineFrame first <|> frameReference first <|> copyReference first <|> route first/(inlineFrame first <|> (frameReference first <|> (copyReference first <|> route first)))/' copy.hs > right.hs
sed '/^payloadLength =/s/65535/3/g' copy.hs > small.hs
sed 's/<|> frameReference first <|> inlineFrame/<|> try (frameReference first) <|> inlineFrame/' reverse.hs > retry.hs
for name in base limits copy reorder reverse retry right small; do
    ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "obj-$name" "$name.hs" -o "$name"
done
