#!/usr/bin/env bash
# Run from cod-seed. The first argument is papers/examples from cod-effects.
set -euo pipefail
examples=$(realpath "${1:?supply the paper examples directory}")
tool=$(realpath "${2:-build/checked/bin/cod-booter}")
here=workloads/level-3/composition
prior=workloads/level-3/declarative
tokens=workloads/level-3/transfer-manifest
ed=$tokens/authoring
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
root=$stage/workloads/level-3
base=$root/control
mkdir -p "$base"
ln -s "$PWD/booter" "$stage/booter"
git archive 16e6c8e "$tokens" | tar -xC "$base" --strip-components=3
python3 "$tokens/../pinned-clauses.py" "$base"
cp "$ed"/{Edits,Observe}.cod "$base/"
cp "$ed"/trivia.{manifest,expected} "$stage/"
cp "$prior"/order.{manifest,expected} "$stage/"
printf 'frame dispatch ?\ncopy dispatch from notice\n' > "$stage/group.manifest"
printf 'error | 15 | "="\nalias | 17 | 42 | 22 | 30 | 36 | 42\n' > "$stage/group.expected"
q=workloads/level-3/native-action-bind
bash "$q/prefix.sh" "$tool" "$stage/private"
tool=$stage/private/bin/cod-booter
src=$stage/private/lib/cod/monad
variant=parser
cp "$here"/{Manifest,FrameReference,Route}.cod "$ed"/{Edits,Observe}.cod \
    "$ed/reject/Reject.cod" "$ed/views/dynamic/InlineFrame.cod" "$tokens/ManifestTokens.cod" "$src/"
patch -s -d "$src" -p1 --fuzz=0 < "$prior/drivers.diff"
patch -s -d "$src" -p1 --fuzz=0 < "$q/parser/manifest.diff"
sed -i 's|"./Manifest.cod"|"monad"|' "$src"/{Edits,Observe}.cod
assemble() {
    cat "$src/Manifest.cod" "$q/parser/Choice.cod" > "$src/__modu__.cod"
}
reference() {
    local source=$1 name=$2
    ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/obj-$name" \
        "$source" -o "$stage/reference"
}
compare_hs() {
    "$stage/reference" "$stage/$1.manifest" | python3 "$ed/rows.py" hs > "$stage/hs"
    diff -u "$2" "$stage/hs"
}
link_reader() {
    "$tool" --check-declarations "$src/Edits.cod"
    "$tool" "$src/Edits.cod" "$stage/reader.o"
    .deps/llvm/bin/clang -O1 -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve \
        "$prior/observe_storage.c" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first "$stage/reader.o" \
        build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/reader"
}
compare_cod() {
    cp "$stage/$1.manifest" "$src/changes.manifest"
    (cd "$src" && "$stage/reader") 2> "$stage/storage" | python3 "$ed/rows.py" cod > "$stage/actual"
    diff -u <(cat "$2" "$2") "$stage/actual"
    [[ $(cut -d, -f1 "$stage/storage" | tr -d '\n') == PNPNG ]]
    if [[ $1 == changes ]]; then
        printf '%s %s object=%s symbols=%s\n' "$variant" "$edit" "$(stat -c %s "$stage/reader.o")" \
            "$(nm --defined-only "$stage/reader.o" | awk '$2 ~ /^[tT]$/ { count++ } END { print count }')"
        cat "$stage/storage"
    fi
}

for edit in limits copy reorder; do
    patch -s -d "$base" --fuzz=0 -p1 < "$ed/$edit.diff"
    if [[ $edit == limits ]]; then
        files=(changes trivia)
        for ext in manifest expected; do head -15 "$ed/changes.$ext" > "$stage/changes.$ext"; done
    else
        files=(changes trivia group order)
        cp "$ed"/changes.{manifest,expected} "$stage/"
    fi
    reference "$base/Reference.hs" "$edit"
    for file in "${files[@]}"; do compare_hs "$file" "$stage/$file.expected"; done
    if [[ $edit == copy ]]; then
        sed 's/inlineFrame first <|> frameReference first/frameReference first <|> inlineFrame first/' \
            "$base/Reference.hs" > "$stage/Flip.hs"
        reference "$stage/Flip.hs" flip
        compare_hs order "$prior/flipped.expected"
        sed 's/payloadLength = limitedDecimal 65535/payloadLength = limitedDecimal 3/' \
            "$base/Reference.hs" > "$stage/Small.hs"
        reference "$stage/Small.hs" small
        "$stage/reference" "$stage/order.manifest" | python3 "$ed/rows.py" hs > "$stage/small"
        grep -q '^error | 14 | !payload length exceeds 65535 bytes' "$stage/small"
    fi
    cp "$base/Reference.hs" "$stage/$edit.hs"
    cp "$base/Manifest.cod" "$stage/$edit.cod"
    if [[ $edit == copy ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$q/parser/copy.diff"
    elif [[ $edit == reorder ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$here/reorder.diff"
    fi
    assemble
    cp "$src/Manifest.cod" "$stage/$variant-$edit.cod"
    "$tool" --check-declarations "$src/Observe.cod"
    "$tool" --run "$src/Observe.cod" | python3 "$ed/probe.py" > "$stage/probe"
    diff -u "$examples/dependent-rules/probe.expected" "$stage/probe"
    link_reader
    for file in "${files[@]}"; do compare_cod "$file" "$stage/$file.expected"; done
    if [[ $edit == copy ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$here/flip.diff"
        assemble
        link_reader
        compare_cod order "$prior/flipped.expected"
        cp "$stage/$variant-copy.cod" "$src/Manifest.cod"
        # Only a configured frame should observe the new argument.
        sed -i 's/maximum <- 65535:UInt64/maximum <- 3:UInt64/' "$src/Edits.cod"
        assemble
        link_reader
        compare_cod order "$stage/small"
        sed -i 's/maximum <- 3:UInt64/maximum <- 65535:UInt64/' "$src/Edits.cod"
        echo "$variant single expression flip and caller policy passed"
    fi
done
for item in "$stage"/{parser-*.cod,copy.hs,limits.hs,reorder.hs} "$q/parser/Choice.cod"; do
    echo "$(basename "$item") $(grep -c '[^[:space:]]' "$item") nonblank lines"
done
