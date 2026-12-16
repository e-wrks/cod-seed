#!/bin/bash
# Hold the application at the five-way copy edit and move its composition
# across the module boundary. Require a located stop on the Plan result.
set -euo pipefail
ulimit -s 65536
q=workloads/level-3/native-action-bind
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
bash "$q/prefix.sh" "$1" "$tmp/private"
tool=$tmp/private/bin/cod-booter
src=$tmp/private/lib/cod/monad
ed=workloads/level-3/transfer-manifest/authoring
cp workloads/level-3/composition/{Manifest,FrameReference,Route}.cod "$ed"/{Edits,Observe}.cod \
    "$ed/reject/Reject.cod" "$ed/views/dynamic/InlineFrame.cod" "$ed/../ManifestTokens.cod" \
    "$q/parser/Prepare.cod" "$src/"
for f in workloads/level-3/declarative/drivers.diff "$q/parser/"{manifest,copy}.diff; do
    patch -s -d "$src" --fuzz=0 -p1 < "$f"
done
sed -i 's|using "./Manifest.cod" { Plan, prepare,|using "./Prepare.cod" prepare;\nusing "monad" { Plan,|' "$src"/{Observe,Edits}.cod
cat "$src/Manifest.cod" "$q/parser/Choice.cod" >"$src/__modu__.cod"
patch -s -d "$src" --fuzz=0 -p1 < "$q/parser/split.diff"
for mode in --check-declarations --emit-c-provider --run; do
    args=()
    if [[ $mode == --emit-c-provider ]]; then args+=("$tmp"); fi
    status=0
    "$tool" "$mode" "$src/Observe.cod" "${args[@]}" >"$tmp/log" 2>&1 || status=$?
    if ! [[ $status == 1 || $status == 2 ]] || ! grep -Fq '__modu__.cod:225:51: error: operand checking failed (code 4)' "$tmp/log"; then
        cat "$tmp/log" >&2
        exit 1
    fi
    echo "$mode stopped at ref Plan in G"
done
