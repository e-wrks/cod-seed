#!/bin/bash
# Private comparison. The shared installation stays read-only.
set -euo pipefail
ulimit -s 65536
q=workloads/level-3/native-action-bind
a=workloads/level-3/generic-action-architecture
tool=$(realpath "${1:?private compiler}")
effects=$(realpath "${2:?archived cod-effects}")
python3 -B "$a/check.py" "$tool"
python3 -B "$a/rank.py" "$tool"
bash "$a/profile.sh" "$tool"
probe=$(mktemp -d)
trap 'rm -r -- "$probe"' EXIT
.deps/llvm/bin/clang -std=c17 -Wall -Wextra -Werror "$a/micro.c" -o "$probe/micro"
"$probe/micro"
bash "$a/replay.sh" "$tool" "$effects"
bash "$q/neighbors.sh" "$tool"
bash "$q/../action-capabilities/units.sh" "$tool"
bash "$q/split.sh" "$tool"
bash workloads/level-2/type-qualified/continuations.sh "$tool"
bash "$a/application.sh" "$effects/papers/examples" "$tool"
bash "$a/application.sh" "$effects/papers/examples" "$tool" imported
