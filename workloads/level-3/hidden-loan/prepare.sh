#!/bin/bash
# Reconstruct d62c263, then build the loan trial and separate slice checker.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
w=$(realpath "${1:?empty scratch directory}")
cd "$level/../.."
bash "$level/mixed-owners/assemble.sh" "$w/base"
apply() { patch -s --batch --fuzz=0 -d "$w/base" -p1 < "$1/compiler.patch"; }
apply "$level/mixed-owners"
sed -i 's/resolve_action_type(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/resolve_scoped_contract(source, nodes, bindings, work, state, annotation, owner_past + 1:UInt64)/' "$w/base/booter/cod/semantics/NameResolution.cod"
apply "$level/stored-action"
patch -s --batch --fuzz=0 -p1 -d "$w/base" < "$level/singleton-choice/identity.patch"
patch -s --batch --fuzz=0 -p1 -d "$w/base" < "$level/bind-lifetime/compiler.patch"
apply "$level/choice-exits"
apply "$level/shared-bind"
apply "$level/boolean-retry"
apply "$level/view-bind"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/base"
mkdir "$w/trial"
cp -a "$w/base/booter" "$w/trial/"
patch -s --batch --fuzz=0 -p1 -d "$w/trial" < "$here/compiler.patch"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/trial" "$w/base/build/bin/cod-seed"
bash "$here/checker/build.sh" "$w/base"
