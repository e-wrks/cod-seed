#!/usr/bin/env bash
# Pass the archived papers/examples/grammar-authoring directory.
set -euo pipefail
controls=$(realpath "${1:?pass the paper grammar-authoring directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
stage=$(mktemp -d "${TMPDIR:-/tmp}/operators.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
mkdir -p "$stage/workloads/level-3/input" "$stage/bin" "$stage/lib"
ln -s "$PWD/booter" "$stage/booter"
ln -s "$PWD/booter/library" "$stage/lib/cod"
ln -s "$PWD/.deps/llvm/bin/clang" "$stage/bin/clang"
cp build/checked/bin/cod-booter "$stage/bin/"
src=$stage/workloads/level-3/input
cp "$here/Reader.cod" "$src/"
build() {
    local version=$1
    "$stage/bin/cod-booter" --check-declarations "$src/Reader.cod"
    "$stage/bin/cod-booter" "$src/Reader.cod" "$stage/$version.o"
    "$stage/bin/clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/$version.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/$version.bin"
    printf '#!/usr/bin/env bash\nexec python3 %q %q "$@"\n' "$here/render.py" "$stage/$version.bin" > "$stage/$version"
    chmod +x "$stage/$version"
}
build before
patch -s -d "$src" -p1 --fuzz=0 < "$here/inherit.diff"
build after
bash "$controls/compare.sh" "$stage/before" "$stage/after"
for version in before after; do
    "$stage/$version" "$here/ties.input" > "$stage/ties"
    diff -u "$here/ties.expected" "$stage/ties"
done
