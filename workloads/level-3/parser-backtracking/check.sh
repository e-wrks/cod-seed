#!/usr/bin/env bash
set -euo pipefail
build=$(realpath "${1:-build}")
tool=$(realpath "${2:-$build/bin/cod-booter}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
ulimit -s 65536
ulimit -c 0
reader=$here/../operator-declarations
stage=$(mktemp -d "${TMPDIR:-/tmp}/checkpoints.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
src=$stage/workloads/level-3/input
mkdir -p "$src"
ln -s "$PWD/booter" "$stage/booter"

check() {
    "$tool" --check-declarations "$1"
    "$tool" --emit-c-provider "$1" "$stage"
    test -s "$stage/cod_providers.c" && test -s "$stage/cod_providers.h" || exit 1
    rm "$stage"/cod_providers.{h,c}
}

link() {
    "$build/bin/clang" -O1 "${@:3}" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -I"$build/first" \
        "$stage/$1.o" "$build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c \
        "$build/lib/libcod-runtime.a" -o "$stage/$2"
}

build() {
    local version=$1
    check "$src/Reader.cod"
    "$tool" "$src/Reader.cod" "$stage/$version.o"
    link "$version" "$version.bin"
    printf '#!/usr/bin/env bash\nexec python3 %q %q "$@"\n' "$reader/render.py" "$stage/$version.bin" > "$stage/$version"
    chmod +x "$stage/$version"
}

# Insert only test operations before the normal file loop.
probe() {
    sed '1i using "pcl" { attempt, continue_with, end_of_input, look_ahead, repeat_until };
        /proc read_file(/,/^}/ { /ref issue:Diagnostic/ r '"$here/$1.inc"'
        }' "$stage/plain" > "$src/Reader.cod"
    grep -q 'assert run.outcome' "$src/Reader.cod"
    build "$2"
    "$stage/$2" "$here/$1.input" > "$stage/$2.out"
    diff -u "$here/$2.expected" "$stage/$2.out"
}
cp "$reader/Reader.cod" "$src/Reader.cod"
build before
cp "$src/Reader.cod" "$stage/plain"
probe replay replay
probe nested nested
probe repeat repeat
cp "$stage/plain" "$src/Reader.cod"
patch -s --fuzz=0 -p1 -d "$src" < "$reader/inherit.diff"
build after
for version in before after; do
    "$stage/$version" "$here/damaged.input" > "$stage/report"
    diff -u "$here/damaged.expected" "$stage/report"
    "$stage/$version" "$reader/unicode.input" > "$stage/report"
    diff -u "$reader/unicode.expected" "$stage/report"
    "$stage/$version" "$reader/ties.input" > "$stage/report"
    diff -u "$reader/ties.expected" "$stage/report"
    "$stage/$version" "$here/../reader-adapters/recovery.input" > "$stage/report"
    diff -u "$here/../reader-adapters/recovery.expected" "$stage/report"
done
# An invalid byte never belongs to a spelling. Keep the accepted prefix,
# diagnose the offending byte, and allow recovery on the following line.
printf 'infixl 5 (+)\ninfixr 9 (\xff)\ninfixr 9 (+\xfe)\n\xff\nabc\xff\nq+r\nok()\n' > "$stage/broken"
"$stage/before" "$stage/broken" > "$stage/report"
diff -u - "$stage/report" <<'ROWS'
define +@10..11 Lft 5
error at 23 expected operator
error at 37 expected ")"
error at 40 expected "infix", term
error at 45 expected "(", "+", end of statement
tree (q@47..48 +@48..49#10 r@49..50)
tree ok@51..53()@55
ROWS
echo "EOF replay, nested success, Unicode spellings, recovery and earlier operator controls matched"

check "$here/Layers.cod"
"$tool" --run "$here/Layers.cod" > "$stage/report"
diff -u <(printf '6\n1\n') "$stage/report"
echo "Visibility, independent counters, recovery and progress checks passed"

# These pre-existing clients exercise their own 32/64-bit run storage.
control() {
    local input=$here/../$1.cod
    "$tool" --run "$input" > "$stage/report"
    diff -u <(echo "$2") <(paste -sd ' ' "$stage/report")
    echo "$1 passed"
}
control authored-operators/CheckRuneRead '1 1'
control authored-operators/CheckRepeatToEnd '1 1'
control authored-operators/CheckRecoveryHints '1 1'
control transfer-manifest/CheckDiagnosticHistory '1 1 1 1 1 1 1 1'
control transfer-manifest/CheckDecimalHint '1 1'
control transfer-manifest/CheckObserving '111111 111111'
check "$here/Keyword.cod"
"$tool" --run "$here/Keyword.cod" > "$stage/report"
diff -u <(echo "0 0 1 1") <(paste -sd ' ' "$stage/report")
check "$here/CustomTie.cod"
"$tool" --run "$here/CustomTie.cod" > "$stage/report"
diff -u <(echo "0 2 0 2 0 1 0 1") <(paste -sd ' ' "$stage/report")
echo "The custom error selected its own recovery cursor and expected byte in both orders"
check "$here/Entry.cod"
"$tool" --run "$here/Entry.cod" > "$stage/report"
# Empty fallback at entry, complete exhaustion, consuming success, then
# the committed right production with the hints of the entered arms.
diff -u <(echo "0 119 121 0 119 121 1 120 1 120 1 121 1 121 0 113 119 121 0 119 121") <(paste -sd ' ' "$stage/report")
echo "Both groupings and nested recovery passed"

# Reuse the two original callers. Change imports and the identity of
# the public rejection symbol. Both spellings of trace literals must run.
run_rule() {
    check "$1"
    "$tool" --run "$1" > "$stage/report"
    diff -u <(echo "$2") <(paste -sd ' ' "$stage/report")
}
cut_cases=$here/../parser-authoring/cut
sed 's/"pcl\/Boundary.cod"/"pcl"/' "$cut_cases/Free.cod" > "$src/Free.cod"
sed -e 's/"pcl\/Boundary.cod"/"pcl\/Parsing.cod"/' \
    -e 's/^using symbol "pcl\/Parsing.cod" @reject/using "pcl" Parsing/' \
    -e 's/@reject/Parsing::@reject/g' "$cut_cases/Nested.cod" > "$src/Nested.cod"
for name in Free Nested; do
    expected='1 2 0'
    if [[ $name == Nested ]]; then expected='4 0 3 1'; fi
    run_rule "$src/$name.cod" "$expected"
    sed -E 's/@print\(([0-9]+)\)/@print(\1:UInt64)/g' "$src/$name.cod" > "$src/Typed.cod"
    run_rule "$src/Typed.cod" "$expected"
done
run_rule "$here/Literal.cod" "0 1 5 5"
run_rule "$here/Optional.cod" "0 1 7 0 119 120 121 0 7 1 120 121 1 7 1 122 1"
run_rule "$here/Steps.cod" "0 119 121 0 119 121 1 120 1 120 1 121 1 121"
run_rule "$here/Commit.cod" "2 0 2 7 41 2 8 1"
run_rule "$here/Unwind.cod" "50 51 41 52 1 7"
# Outward success must finish both the choice and the continuation.
# An unwinding checked failure has no such normal delivery.
run_rule "$here/Delivery.cod" "0 120 121 1 121 0 120 113 0 121 1 120 1 121 0 120 121"
run_rule "$here/ReturnFailure.cod" "50 51 41 52 1 7"
sed -e 's/    throw Fault.*/    return/' -e 's/assert !pending.delivered/assert pending.delivered/' \
    "$here/ReturnFailure.cod" > "$src/Returned.cod"
run_rule "$src/Returned.cod" "50 51 0 7"
echo "Current-session calls matched hints, commitment, recovery and failed delivery"

mkdir "$stage/rejected"
for count in published offset; do
    sed "s/run.state.visible <- 1:GrammarMark;/run.state.visible <- run.state.$count;/" "$here/Layers.cod" > "$src/Wrong.cod"
    for mode in --check-declarations --emit-c-provider --run; do
        args=()
        if [[ $mode == --emit-c-provider ]]; then args=("$stage/rejected"); fi
        if "$tool" "$mode" "$src/Wrong.cod" "${args[@]}" > "$stage/report" 2>"$stage/error"; then exit 1; fi
        grep -Fq 'Wrong.cod:20:5: error: operand checking failed (code 2)' "$stage/error"
        test ! -s "$stage/report"
        test -z "$(ls -A "$stage/rejected")"
    done
done
echo "Both unbranded counts rejected"
