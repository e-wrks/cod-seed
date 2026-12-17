#!/bin/bash
# Independent old value-parameter control. Adjust only the clause introducers
# in the disposable archive, including the declarations in the Python driver.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared scratch directory}")
cd "$here/../../.."
d=$(mktemp -d "$w/controls.XXXXXXXX")
trap 'rm -r -- "$d"' EXIT
git archive 54bf281 workloads/level-3/{generic-action-architecture/rank.py,action-contracts/rank,action-contracts/world.py} | tar -xC "$d"
(
    cd "$d/workloads/level-3"
    sed -i 's/where \[/∀[/g' generic-action-architecture/rank.py action-contracts/rank/*.cod
    TMPDIR="$d" python3 -B generic-action-architecture/rank.py "$w/trial/build/bin/cod-booter"
)
cp "$here"/*.cod "$d/"
cd "$d"
sed -i 's/defaults via/derives from/' Vendor.cod
for stage in base trial; do
    "$w/$stage/build/bin/cod-booter" Client.cod "$stage.o"
done
cmp base.o trial.o
sed -i '1iusing "./Plant.cod" SameSeal;' Client.cod
"$w/trial/build/bin/cod-booter" Client.cod plant.o
size base.o trial.o plant.o
stat -c '%n %s' base.o trial.o "$w"/{base,trial}/build/bin/cod-booter
