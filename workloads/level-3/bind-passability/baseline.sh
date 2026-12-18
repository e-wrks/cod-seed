#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private scratch directory}")
cd "$here/../../.."
# Capture the installation before the first private build. Keep the original
# snapshot if preparation is accidentally repeated in the same directory.
(
    set -o noclobber
    {
        sha256sum build/bin/cod-booter build/bin/cod-seed build/checked/bin/cod-booter \
            build/lib/libcod-llvm.a build/lib/libcod-runtime.a
        find -L build/lib/cod -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum
    } > "$w/preserve"
)
level=$(dirname "$here")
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
# Stage the same cumulative sources as joined-cap. Only the last driver is needed.
for part in nested-forwarding/inferred three-stops/compiler action-rebinding/compiler cap-admission/compiler cap-forwarding/compiler cap-agreement/compiler cap-invocation/compiler fallback-entry/compiler nested-caps/compiler joined-cap/compiler; do
    patch -s --batch --fuzz=0 -d "$w/base" -p1 < "$level/$part.patch"
done
bash "$level/mixed-owners/build.sh" "$PWD" "$w/base"
