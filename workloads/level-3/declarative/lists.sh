#!/usr/bin/env bash
# Keep the paired edits pinned. Translate only extracted declarations.
set -euo pipefail
examples=$(realpath "${1:?pass papers/examples/grammar-authoring at cod-effects 3194180}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp "$examples"/{Trace.cod,Trace.hs,arguments.cost,grammar.diff,library.diff} "$tmp"
python3 "$here/../pinned-clauses.py" "$tmp" "$tmp/grammar.diff" "$tmp/library.diff"
sed '/^git -C .* archive /a python3 "$repo/workloads/level-3/pinned-clauses.py" booter "$work"' \
    "$examples/lists.sh" > "$tmp/lists.sh"
bash "$tmp/lists.sh" "$PWD"

# The named recursion trial uses exactly the expression column from those
# 19 records. Check the full-file tree and recovery through the control above.
cp "$here"/{Alternatives,Recursive}.cod "$here/../transfer-manifest/ManifestTokens.cod" "$tmp/"
awk -F ' = ' 'NF != 2 || $2 !~ /^[a-z(), +]+$/ { exit 1 } { print $2 }
    END { if (NR != 19) exit 1 }' "$tmp/arguments.cost" > "$tmp/expressions"
awk '{ print "inspect(\"" $0 "\", false); inspect(\"" $0 "\", true);" }' "$tmp/expressions" >> "$tmp/Recursive.cod"
ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$tmp/obj" "$here/Recursive.hs" -o "$tmp/list"
"$tmp/list" < "$tmp/expressions" > "$tmp/reference"
for original in build/bin/cod-booter build/checked/bin/cod-booter; do
    dest=$tmp/${original//\//-}
    bash "$here/../parser-backtracking/stage.sh" "$dest" "$original"
    tool=$dest/bin/cod-booter
    "$tool" --check-declarations "$tmp/Recursive.cod"
    "$tool" --run "$tmp/Recursive.cod" > "$tmp/out"
    diff -u "$tmp/reference" "$tmp/out"
    echo "$tool matched both list policies on 19 recursive expressions"
done
