#!/usr/bin/env bash
set -euo pipefail
controls=$(realpath "${1:?pass the pinned grammar-authoring directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
ulimit -s 65536
ulimit -c 0
reader=$here/../operator-declarations
stage=$(mktemp -d "${TMPDIR:-/tmp}/checkpoints.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
src=$stage/workloads/level-3/input
tool=$stage/bin/cod-booter
mkdir -p "$src" "$stage/bin" "$stage/lib"
ln -s "$PWD/booter" "$stage/booter"
cp -a booter/library "$stage/lib/cod"
ln -s "$PWD/.deps/llvm/bin/clang" "$stage/bin/clang"
ln -s "$PWD/build/lib/libcod-runtime.a" "$stage/lib/"
cp build/checked/bin/cod-booter "$tool"

check() {
    "$tool" --check-declarations "$1"
    "$tool" --emit-c-provider "$1" "$stage"
    test -s "$stage/cod_providers.c" && test -s "$stage/cod_providers.h" || exit 1
    rm "$stage"/cod_providers.{h,c}
}

link() {
    "$stage/bin/clang" -O1 "${@:3}" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/$1.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/$2"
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
    sed '1i using "pcl" { attempt, end_of_input, look_ahead, repeat_until };
        /proc read_file(/,/^}/ { /ref issue:Diagnostic/ r '"$here/$1.inc"'
        }' "$stage/plain" > "$src/Reader.cod"
    grep -q 'assert run.outcome' "$src/Reader.cod"
    build "$2"
    "$stage/$2" "$here/$1.input" > "$stage/$2.out"
    diff -u "$here/$2.expected" "$stage/$2.out"
}
git show 7da160a5b6419cfb4b3288d5c620f2781052b30f:workloads/level-3/operator-declarations/Reader.cod > "$src/Reader.cod"
build original
cp "$src/Reader.cod" "$stage/plain"
probe replay baseline
patch -s --fuzz=0 -p1 -d "$stage/lib/cod/pcl" < "$here/pcl.diff"
# The installed regression compiler predates the declaration introducer.
sed 's/∀\[/where [/g' "$reader/Reader.cod" > "$src/Reader.cod"
build before
cp "$src/Reader.cod" "$stage/plain"
probe replay replay
probe nested nested
probe repeat repeat
cp "$stage/plain" "$src/Reader.cod"
sed 's/∀\[/where [/g' "$reader/inherit.diff" | patch -s --fuzz=0 -p1 -d "$src"
build after
size -A "$stage"/{original,before}.o | grep -E '(\.o |^\.text )'
# The operator reader acquires result N followed by scratch P. The
# existing observer also expects a grammar region, absent here.
sed 's/"GNP"/"NP"/' "$here/../declarative/observe_storage.c" > "$stage/observe.c"
for version in original before; do
    link "$version" "$version.cost" "$stage/observe.c" \
        -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve
    for sample in replay damaged; do
        echo "$version $sample"
        "$stage/$version.cost" "$here/$sample.input" > "$stage/$version.$sample" 2> "$stage/reservations"
        cat "$stage/reservations"
    done
done
for sample in replay damaged; do
    cmp "$stage/original.$sample" "$stage/before.$sample"
done
bash "$controls/compare.sh" "$stage/before" "$stage/after"
ghc -v0 -Wall -Werror -O0 -package megaparsec-9.8.3 -outputdir "$stage/ref" \
    "$controls/Operators.hs" -o "$stage/reference"
for version in original before after reference; do
    "$stage/$version" "$here/damaged.input" > "$stage/report"
    diff -u "$here/damaged.expected" "$stage/report"
    if [[ $version != reference ]]; then
        "$stage/$version" "$reader/ties.input" > "$stage/report"
        diff -u "$reader/ties.expected" "$stage/report"
        "$stage/$version" "$here/../reader-adapters/recovery.input" > "$stage/report"
        if [[ $version == original ]]; then
            git show 7da160a:workloads/level-3/reader-adapters/recovery.expected | diff -u - "$stage/report"
        else
            diff -u "$here/../reader-adapters/recovery.expected" "$stage/report"
        fi
    fi
done
echo "EOF replay, nested success, recovery and earlier operator controls matched"

check "$here/Layers.cod"
"$tool" --run "$here/Layers.cod" > "$stage/report"
diff -u <(printf '6\n1\n') "$stage/report"
echo "Visibility, independent counters, recovery and progress checks passed"

# These pre-existing clients exercise their own 32/64-bit run storage.
control() {
    local input=$here/../$1.cod
    cp "$input" "$src/Control.cod"
    "$tool" --run "$src/Control.cod" > "$stage/report"
    diff -u <(echo "$2") <(paste -sd ' ' "$stage/report")
    echo "$1 passed"
}
control authored-operators/CheckRepeatToEnd '1 1'
control authored-operators/CheckRecoveryHints '1 1'
control transfer-manifest/CheckDiagnosticHistory '1 1 1 1 1 1 1 1'
control transfer-manifest/CheckDecimalHint '1 1'
control transfer-manifest/CheckObserving '111111 111111'
