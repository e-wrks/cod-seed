#!/bin/bash
# Migrate only declarations in disposable copies of the reviewed controls.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
cd "$here/../../.."
ulimit -s 65536
for package in action-factory-results action-factory-owners; do
    mkdir "$d/$package"
    cp "$here/../$package/"{*.cod,check.py} "$d/$package/"
done
r=$d/action-factory-results
o=$d/action-factory-owners
cp "$here/../action-factory-results/moves.sh" "$r"
cp "$here/../action-factory-owners/"opposite.{diff,sh} "$o"
# The owner tests include a fragment ending immediately after the bracket.
# The result tests have explicit calls too. Preserve those suffixes.
sed -i 's/where \[/forall[/g' "$o"/*.cod "$o/check.py"
sed -i -E 's/where \[((const )?owner )/forall[\1/g; s/outer where clause/outer generic clause/g' \
    "$r"/*.cod "$r/check.py" "$o/opposite.diff"
if [[ ${2:-} != --combined ]]; then
    sed -i -e "/run('two extra fixed roles'/c\    run('two extra fixed roles', extra)" \
        -e "/run('concrete fixed local limit'/c\    run('concrete fixed local', local)" "$o/check.py"
fi
python3 "$o/check.py" "$tool"
python3 "$r/check.py" "$tool"
bash "$r/moves.sh" "$tool"
bash "$o/opposite.sh" "$tool"
