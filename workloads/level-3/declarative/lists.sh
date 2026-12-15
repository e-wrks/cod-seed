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
