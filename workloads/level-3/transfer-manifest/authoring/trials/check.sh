#!/usr/bin/env bash
# Optional comparisons against the archived #19 examples. Keep capture.diff
# out of this run because its reproducer can crash the hosted program.
set -euo pipefail
examples=$(realpath "${1:?pass the archived examples directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../../../.."
stage=$(mktemp -d "${TMPDIR:-/tmp}/dependent-trials.XXXXXXXX")
trap 'rm -r -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
booter=$PWD/build/checked/bin/cod-booter
# These two rejected spellings use the original consumption comparison.
prior=7da160a5b6419cfb4b3288d5c620f2781052b30f:workloads/level-3/transfer-manifest/authoring
for trial in first exits; do
    src=$stage/$trial
    mkdir "$src"
    git archive 16e6c8e workloads/level-3/transfer-manifest | tar -xC "$src" --strip-components=3
    python3 "$here/../../../pinned-clauses.py" "$src"
    cp "$here"/{Rules,Exits}.cod "$src/"
    git show "$prior/Observe.cod" > "$src/Observe.cod"
    git show "$prior/limits.diff" | patch -s -p1 -d "$src" --fuzz=0
    patch -s -p1 -d "$src" --fuzz=0 < "$here/$trial.diff"
    "$booter" --check-declarations "$src/Observe.cod"
    "$booter" --run "$src/Observe.cod" | python3 "$here/../probe.py" > "$stage/rows"
    diff -u "$examples/dependent-rules/probe.expected" "$stage/rows"
    echo "$trial matched 15 observations"
done
for driver in Boundary CheckSpan; do
    "$booter" --check-declarations "$here/$driver.cod"
    "$booter" --run "$here/$driver.cod" > "$stage/$driver"
done
diff -u <(printf '1\n99\n') "$stage/Boundary"
diff -u <(printf '1\n') "$stage/CheckSpan"
echo 'Guarded and escaping branches gave 1 and 99. The span ended at 1.'

# Replay the typed span edit through the existing before/after reader test.
path=workloads/level-3/operator-declarations
git archive aa19611 "$path" | tar -xC "$stage"
python3 "$here/../../../pinned-clauses.py" "$stage/$path" "$stage/$path/inherit.diff"
for item in build booter .deps; do ln -s "$PWD/$item" "$stage/$item"; done
cp "$here/Spanned.cod" "$stage/$path/"
patch -s -p1 -d "$stage/$path" --fuzz=0 < "$here/span.diff"
sed -i 's/cp "$here\/Reader.cod"/cp "$here\/Reader.cod" "$here\/Spanned.cod"/' "$stage/$path/check.sh"
bash "$stage/$path/check.sh" "$examples/grammar-authoring"
