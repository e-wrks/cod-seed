#!/bin/bash
# Replay the original script with the one status difference observed on
# both private builds. Keep its location for the relative source paths.
set -euo pipefail
driver=workloads/level-2/call-clauses/check.sh
here=$(dirname "$(realpath "$0")")
program=$(patch -s --fuzz=0 -o - "$driver" <"$here/clauses.diff")
bash -c "$program" "$driver" "$@"
