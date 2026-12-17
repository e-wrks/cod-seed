#!/bin/bash
# Total caller text, including preparation, dispatch and result use.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
for name in Slot Replaced Stored; do
    sed -E 's/where \[((const )?owner )/∀[\1/g' "$here/../action-invocation-labels/$name.cod" > "$d/$name.cod"
done
sed -e '/^data Slot/d' -e '/const ref slot/d' -e 's/slot.op(c)/a(c)/' "$d/Slot.cod" > "$d/Direct.cod"
for name in Direct Slot Replaced Stored; do
    "$tool" "$d/$name.cod" "$d/$name.o"
    size -A "$d/$name.o" | awk -v name="$name" '$1 == ".text" { print name, $2 }'
done
