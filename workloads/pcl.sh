#!/bin/bash
# Two CoD readers. All edits and build products stay in a disposable directory.
set -euo pipefail
ulimit -s 65536
cd "$(dirname "$(realpath "$0")")/.."
level=$PWD/workloads/level-3
manifest=$level/parser-authoring
operators=$level/operator-declarations
profile=$level/private-profile
scratch=${TMPDIR:-/tmp}
if [[ -d /ws/EvtWorks/cod-stages ]]; then scratch=/ws/EvtWorks/cod-stages; fi
tmp=$(mktemp -d "$scratch/pcl-review.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
export TMPDIR=$tmp
if (( $# )); then
    driver=$(realpath "$1")
else
    echo "Preparing the private CoD compiler..."
    driver=$tmp/driver
    mkdir "$driver"
    bash "$profile/prepare.sh" "$driver"
    bash "$profile/build.sh" "$driver"
fi
sha256sum --quiet -c "$driver/preserve"
bash "$manifest/stage.sh" "$driver" "$tmp"
app=$tmp/workloads/level-3/readers
mkdir -p "$app"

# Both readers use the checkout's native file providers.
link() {
    "$tmp/bin/cod-booter" "$app/$1.cod" "$tmp/$1.o"
    .deps/llvm/bin/clang -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first "$tmp/$1.o" build/first/cod_providers.c \
        booter/native/{path,source,source_use}_provider.c build/lib/libcod-runtime.a -o "$tmp/$1"
}
read_frames() {
    cp "$app/Reader.cod" "$app/$1.cod"
    link "$1"
    (cd "$app" && "$tmp/$1") | python3 "$level/transfer-manifest/authoring/rows.py" cod > "$tmp/$1.rows"
    diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/$1.rows"
}
edit() { patch --batch --fuzz=0 -s -p1 -d "$app" "${@:2}" < "$manifest/$1.diff"; }

echo "1. Read the manifest twice with each version of the same grammar"
cp "$manifest"/{Tree,Reader}.cod "$app/"
cp "$manifest/frames.manifest" "$app/changes.manifest"
edit copy -R
sed 's/^alias | 90 .*/error | 90 | "frame" | "note" | "route"/' "$manifest/frames.expected" > "$tmp/expected"
read_frames before
edit copy
cmp "$manifest/Reader.cod" "$app/Reader.cod"
cp "$manifest/frames.expected" "$tmp/expected"
read_frames copy
edit reverse
edit small
sed '1cerror | 14 | !payload length exceeds 3 bytes
3cerror | 56 | !payload length exceeds 3 bytes' "$manifest/frames.expected" > "$tmp/expected"
read_frames limited
python3 "$manifest/show.py" "$app/changes.manifest" "$tmp"/{before,copy,limited}.rows

echo
echo "2. Learn operators, recover and read the surviving trees"
cp "$operators/Reader.cod" "$app/Operators.cod"
link Operators
input=$level/parser-backtracking/damaged
python3 "$operators/render.py" "$tmp/Operators" "$input.input" > "$tmp/trees"
diff -u "$input.expected" "$tmp/trees"
sed -E '/^error/!{s/@[0-9]+(\.\.[0-9]+)?//g; s/#[0-9]+//g; s/,/, /g; s/Lft/left/; s/Rgt/right/;}' "$tmp/trees" |
    paste "$input.input" - | awk -F '\t' '{printf "%-31s %s\n", $1, $2}'

# Apply the grammar's opt-in to the same strict reader.
gaps=$operators/missing
echo
echo "Keep omitted arguments in a damaged call"
python3 "$operators/render.py" "$tmp/Operators" "$gaps/calls.input" > "$tmp/strict"
diff -u <(printf 'error at 4 expected term\ntree ok@16..18()@20\n') "$tmp/strict"
patch --batch --fuzz=0 -s "$app/Operators.cod" < "$gaps/reader.diff"
link Operators
python3 "$operators/render.py" "$tmp/Operators" "$gaps/calls.input" > "$tmp/recovered"
diff -u "$gaps/calls.expected" "$tmp/recovered"
printf 'Input      %s\nStrict     %s\n' "$(head -1 "$gaps/calls.input")" "$(head -1 "$tmp/strict")"
sed -E 's/@[0-9]+\.\.[0-9]+//g; s/\)@[0-9]+/)/g; s/,/, /g; 1s/^/Tolerant   /; 2s/^/Next       /' "$tmp/recovered"
sha256sum --quiet -c "$driver/preserve"
