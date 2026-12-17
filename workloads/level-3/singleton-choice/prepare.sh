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
bash "$mixed/build.sh" "$PWD" "$w/base"
mkdir "$w/trial"
cp -a "$w/base"/{seed,booter} "$w/trial/"
patch -s --batch --fuzz=0 -p1 -d "$w/trial" < "$here/identity.patch"
bash "$mixed/build.sh" "$PWD" "$w/trial" "$w/base/build/bin/cod-seed"
bash "$here/checker/build.sh" "$w/base"
