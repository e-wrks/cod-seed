#!/bin/bash
# Run from the seed root. Copy scripts so all historical expectations stay pinned.
set -euo pipefail
ulimit -s 65536
here=$(realpath "$(dirname "$0")")
old=$here/../action-capabilities
tool=$(realpath "${1:?private compiler}")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
# NoSupply now reaches action contract comparison. Keep rejection mandatory.
mkdir -p "$tmp/action-receivers" "$tmp/action-capabilities"
cp "$here/../action-receivers/Grouping.cod" "$tmp/action-receivers/"
cp -r "$here/../action-receivers/trial" "$tmp/action-receivers/"
sed -i '/yield "NoSupply"/s/, limit$/, wrong/' "$tmp/action-receivers/trial/check.py"
for dir in capability-selection fixity-expressions composition declarative; do
    ln -s "$here/../$dir" "$tmp/$dir"
done
sed 's/ad900fb20c4b99886262b19017240637fa096fec/ffc03b6610fa2ac4544620acd67891a650830b93/' "$old/controls.sh" > "$tmp/action-capabilities/controls.sh"
bash "$tmp/action-capabilities/controls.sh" "$tool" "${2:-../cod-effects}"
bash "$old/units.sh" "$tool"
python3 -B "$old/check.py" "$tool" Stored Timing NoAuthority LeftInline LeftTyped RightInline RightNamed Both
