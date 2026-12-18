#!/bin/bash
# Rebuild the previous inferred-effect comparison in isolation.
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
apply "$level/hidden-loan"
apply "$level/action-intermediate"
bash "$level/mixed-owners/build.sh" "$PWD" "$w/base"
