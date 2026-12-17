#!/bin/bash
# Recreate the reviewed 4cda96e sources without rebuilding intermediate drivers.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
l=$(dirname "$here")
d=$(realpath -m "${1:?new output directory}")
mkdir "$d"
cd "$l/../.."
git archive 28ee9ae91f1a562b86a6fd8dea0239589f4445e0 seed booter | tar -xC "$d"
apply() { patch -s -d "$d" --batch --fuzz=0 -p1 < "$l/$1.patch"; }
for part in action-receivers/trial capability-selection action-capabilities action-contracts \
            native-action-bind generic-action-architecture fused-action-evidence; do
    apply "$part/compiler"
done
for part in seed compiler library; do apply "action-syntax-and-pcl/$part"; done
cp "$l"/action-syntax-and-pcl/pcl/{Alternative,Boundary}.cod "$d/booter/library/pcl/"
for part in action-invocation-and-dispatch scoped-unification explicit-call-admission \
            overload-selection overload-literals integer-zero action-invocation-labels \
            action-factory-results action-factory-owners; do
    apply "$part/compiler"
done
cd "$d"
python3 "$here/universal.py"
