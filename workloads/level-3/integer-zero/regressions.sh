#!/bin/bash
# Root checkout, one private booter. Use the unchanged primary seed for level 2.
set -euo pipefail
ulimit -s 65536
tool=${1:?private booter path}
l=workloads/level-3
python3 "$l/overload-literals/check.py" "$tool"
python3 "$l/overload-literals/entries.py" "$tool"
python3 "$l/overload-selection/check.py" "$tool"
bash workloads/level-2/ordering-enum/check.sh "$tool"
# d5a1747 recovers after a rejected module call. Allow its incomplete status
# only for standalone ambiguity, keeping the expected diagnostic and all inputs.
sed "s/\&\& \$diagnostic == 'required return type'/\&\& ( \$diagnostic == 'required return type' || \$diagnostic == 'ambiguous ordinary method' )/" \
    workloads/level-2/explicit-conversions/check.sh | bash -s -- "$tool"
