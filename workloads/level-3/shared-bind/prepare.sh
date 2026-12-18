#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
mixed=$here/../mixed-owners
prev=$here/../stored-action
w=$(realpath "${1:?empty scratch directory}")
cd "$here/../../.."
bash "$mixed/assemble.sh" "$w/base"
apply() { patch -s --batch --fuzz=0 -d "$w/base" -p1 < "$1/compiler.patch"; }
apply "$mixed"
sed -i 's/resolve_action_type(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/resolve_scoped_contract(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/' "$w/base/booter/cod/semantics/NameResolution.cod"
apply "$prev"
patch -s --batch --fuzz=0 -p1 -d "$w/base" < "$here/../singleton-choice/identity.patch"
patch -s --batch --fuzz=0 -p1 -d "$w/base" < "$here/../bind-lifetime/compiler.patch"
apply "$here/../choice-exits"
bash "$mixed/build.sh" "$PWD" "$w/base"
mkdir "$w/test"
cp -a "$w/base/booter" "$w/test/"
patch -s --batch --fuzz=0 -d "$w/test" -p1 < "$here/compiler.patch"
bash "$mixed/build.sh" "$PWD" "$w/test" "$w/base/build/bin/cod-seed"
for stage in base test; do
    bash "$here/clients.sh" "$w/$stage"
done
