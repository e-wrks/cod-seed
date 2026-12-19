#!/bin/bash
# One reader, independent choices for omitted items and a trailing comma.
set -euo pipefail
ulimit -s 65536
ulimit -c 0
here=$(dirname "$(realpath "$0")")
reader=$(dirname "$here")
level=$(dirname "$reader")
driver=$(realpath "${1:?private driver directory}")
cd "$level/../.."
tmp=$(mktemp -d "$driver/arguments.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
export TMPDIR=$tmp
app=$tmp/workloads/level-3/ops
tool=$tmp/bin/cod-booter
bash "$level/parser-authoring/stage.sh" "$driver" "$tmp"
mkdir -p "$app"
# The reader creates its result region before its parsing scratch.
sed 's/"GNP"/"NP"/' "$level/declarative/observe_storage.c" > "$tmp/watch.c"
link_reader() {
    "$tmp/bin/clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first "$tmp/$1.o" build/first/cod_providers.c \
        booter/native/{path,source,source_use}_provider.c build/lib/libcod-runtime.a "${@:3}" -o "$tmp/$2"
}
build() {
    local file=$app/$1.cod
    mkdir "$tmp/$1.provider"
    "$tool" --check-declarations "$file"
    "$tool" --emit-c-provider "$file" "$tmp/$1.provider"
    test -s "$tmp/$1.provider/cod_providers.c" && test -s "$tmp/$1.provider/cod_providers.h" || exit 1
    "$tool" "$file" "$tmp/$1.o"
    link_reader "$1" "$1"
    echo "$1 .text $(size -A "$tmp/$1.o" | awk '$1==".text" {print $2}')"
}
read_rows() {
    timeout 15 python3 -B "$reader/render.py" "$tmp/$1" "$2" > "$tmp/rows"
}
compare() {
    read_rows "$1" "$2.input"
    diff -u "$2.expected" "$tmp/rows"
}
# Observe real backing changes separately from reservation counts.
moves() {
    link_reader "$1" "$1.move" "$level/fixity-expressions/observe_move.c" -DTRACE_MOVES -Wl,--wrap=mremap
    timeout 15 "$tmp/$1.move" "$here/edges.input" > "$tmp/moved" 2> "$tmp/moves"
    "$tmp/$1" "$here/edges.input" > "$tmp/plain"
    cmp "$tmp/plain" "$tmp/moved"
    echo "$1 edges moves $(grep -cx move "$tmp/moves")"
    grep -Fxq move "$tmp/moves"
}
measure() {
    link_reader "$1" "$1.cost" "$tmp/watch.c" \
        -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve
    moves "$1"
    for sample in "$here/calls.input" "$tmp/valid"; do
        "$tmp/$1" "$sample" > "$tmp/plain"
        "$tmp/$1.cost" "$sample" > "$tmp/observed" 2> "$tmp/storage"
        cmp "$tmp/plain" "$tmp/observed"
        diff -u <(printf 'P\nN\n') <(cut -d, -f1 "$tmp/storage")
        echo "$1 ${sample##*/}"
        cat "$tmp/storage"
    done
}
sed 's/,,/,b,/g' "$here/calls.input" > "$tmp/valid"
cp "$reader/Reader.cod" "$app/Reader.cod"
patch --fuzz=0 -s -p1 -d "$app" < "$here/reader.diff"
mv "$app/Reader.cod" "$app/Edited.cod"
cp "$reader/Reader.cod" "$app/Strict.cod"
sed 's/open_call(step, name.past, false)/open_call(step, name.past, true)/' "$app/Strict.cod" > "$app/Trailing.cod"
sed 's/open_call(step, name.past, false)/open_call(step, name.past, true)/' "$app/Edited.cod" > "$app/Both.cod"

# Compare the untouched grammar before and after the library edit.
lib=$tmp/lib/cod/pcl
patch --fuzz=0 -s -R -p1 -d "$lib" < "$here/pcl.diff"
cp "$app/Strict.cod" "$app/Before.cod"
build Before
measure Before
for input in calls edges comparison; do
    read_rows Before "$here/$input.input"
    cp "$tmp/rows" "$tmp/old-$input"
done
diff -u <(printf 'error at 4 expected term\ntree ok@16..18()@20\n') "$tmp/old-calls"
patch --fuzz=0 -s -p1 -d "$lib" < "$here/pcl.diff"
build Strict
measure Strict
for input in calls edges comparison; do
    read_rows Strict "$here/$input.input"
    diff -u "$tmp/old-$input" "$tmp/rows"
done
compare Strict "$reader/ties"
compare Strict "$level/parser-backtracking/damaged"
build Edited
measure Edited
for input in calls edges comparison retry; do compare Edited "$here/$input"; done
compare Edited "$reader/ties"
build Trailing
read_rows Trailing "$here/calls.input"
grep -Fxq 'error at 4 expected ")", term' "$tmp/rows"
read_rows Trailing "$here/edges.input"
grep -Fxq 'tree f@10..11(a@12..13)@15' "$tmp/rows"
build Both
compare Both "$here/calls"
read_rows Both "$here/edges.input"
diff -u <(cat <<'ROWS'
tree f@0..1()@3
invalid | f@4..5(missing@6,a@7..8)@9 | expected term at 6
tree f@10..11(a@12..13)@15
invalid | f@16..17(missing@18)@20 | expected term at 18
invalid | f@21..22(a@23..24,missing@26,b@28..29)@30 | expected term at 26
invalid | f@31..32(a@33..34,missing@35)@37 | expected term at 35
ROWS
) <(head -6 "$tmp/rows")

# A later EOF requirement fails after both gaps. The next arm must
# inherit the original diagnostic prefix and complete the same row.
sed '1i using "pcl" end_of_input;
 /proc read_file(/,/^}/ { /ref issue:Diagnostic/ r '"$here/retry.inc"'
 }' "$app/Edited.cod" > "$app/Retry.cod"
build Retry
compare Retry "$here/retry"

# Send the native progress error text through the same trace channel.
sed '1i using "pcl" { succeed, CustomMessage };
 /proc named(/,/^}/ { /ref step:ExpressionStep/ r '"$here/no-progress.inc"'
 }
 /behave @print(issue.offset)/a\    case issue.custom of { null -> {}; ref text:const CustomMessage in P -> {\n        behave @print(2:UInt64)\n        behave @print(text.bytes.size)\n        for (i in 0:UInt64 .. text.bytes.size) { behave @print(text.bytes[i]:UInt64) }\n    } }
 ' "$app/Edited.cod" > "$app/Stuck.cod"
build Stuck
printf 'f(,a)\nok()\n' > "$tmp/stuck"
read_rows Stuck "$tmp/stuck"
diff -u <(printf 'error at 2 expected argument expression must advance within input\ntree ok@6..8()@10\n') "$tmp/rows"
sha256sum --quiet -c "$driver/preserve"
echo 'Strict, trailing, missing, both, retry and progress passed'

# Separate open compiler observation. Never require a crash to pass a test.
if [[ ${2:-} == --stress ]]; then
    for count in 10 11 12; do
        awk -v n="$count" 'BEGIN { for (i = 0; i < n; ++i) print "x + y" }' > "$tmp/repeated"
        for exe in Before Strict Edited; do
            status=0
            timeout 10 "$tmp/$exe.move" "$tmp/repeated" > "$tmp/raw" 2> "$tmp/log" || status=$?
            echo "$exe $count lines status $status moves $(grep -cx move "$tmp/log") words $(wc -w < "$tmp/raw")"
        done
    done
fi
