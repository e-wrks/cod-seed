#!/bin/bash
# Private drivers. Reuse the checked-out 1259b0c provider and runtime.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
mixed=$here/../mixed-owners
w=$(realpath "${1:?empty scratch directory}")
cd "$here/../../.."
bash "$mixed/assemble.sh" "$w/base"
patch -s --batch --fuzz=0 -d "$w/base" -p1 < "$mixed/compiler.patch"
cp -a "$w/base" "$w/scope"
sed -i 's/resolve_action_type(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/resolve_scoped_contract(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/' "$w/scope/booter/cod/semantics/NameResolution.cod"
cp -a "$w/scope" "$w/trial"
patch -s --batch --fuzz=0 -d "$w/trial" -p1 < "$here/compiler.patch"
bash "$mixed/build.sh" "$PWD" "$w/base"
for part in scope trial; do
    bash "$mixed/build.sh" "$PWD" "$w/$part" "$w/base/build/bin/cod-seed"
done
