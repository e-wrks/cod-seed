#!/bin/bash
# Assemble the previous driver using its own pinned sources. Omit the ten
# intermediate driver builds and keep the original installation snapshot.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?empty private directory}")
cd "$here/../../.."
test -d "$w" && test -z "$(ls -A "$w")" || exit 1
level=$(dirname "$here")
sed -e "s|^here=.*|here=\"$level/bind-passability\"|" -e '/^bash .*\/build.sh/d' "$level/bind-passability/baseline.sh" > "$w/assemble.sh"
bash "$w/assemble.sh" "$w"
for trial in bind-passability bind-widening bind-loan bind-cap two-formals split-receipt report-pair print-ceiling rated-scorer cap-inclusion; do
    patch -s --batch --fuzz=0 -d "$w/base" -p1 < "$level/$trial/compiler.patch"
done
bash "$level/mixed-owners/build.sh" "$PWD" "$w/base"
