#!/usr/bin/env bash
# Run from cod-seed. The first argument is papers/examples from cod-effects.
set -euo pipefail
examples=$(realpath "${1:?supply the paper examples directory}")

here=workloads/level-3/composition
prior=workloads/level-3/declarative
tokens=workloads/level-3/transfer-manifest
ed=$tokens/authoring
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
export TMPDIR=$stage
build=${BUILD:-build}
tool=$(realpath "${2:-$build/checked/bin/cod-booter}")
ulimit -s 65536
root=$stage/workloads/level-3
base=$root/control
mkdir -p "$base"
ln -s "$PWD/booter" "$stage/booter"
git archive 16e6c8e "$tokens" | tar -xC "$base" --strip-components=3
python3 "$tokens/../pinned-clauses.py" "$base"
# The archived control predates the declaration introducer. Keep call-site where intact.
sed -i -E 's/where \[((const )?owner )/∀[\1/g' "$base"/*.cod
cp "$ed"/{Edits,Observe}.cod "$base/"
cp "$ed"/trivia.{manifest,expected} "$stage/"
cp "$prior"/order.{manifest,expected} "$stage/"
printf 'frame dispatch ?\ncopy dispatch from notice\n' > "$stage/group.manifest"
printf 'error | 15 | "="\nalias | 17 | 42 | 22 | 30 | 36 | 42\n' > "$stage/group.expected"
for variant in configured mixed static; do
    src=$root/$variant
    mkdir "$src"
    cp "$here"/{Manifest,FrameReference,Route}.cod "$prior/Alternatives.cod" \
        "$ed"/{Edits,Observe}.cod "$ed/reject/Reject.cod" "$ed/views/dynamic/InlineFrame.cod" \
        "$tokens/ManifestTokens.cod" "$src/"
    patch -s -d "$src" -p1 --fuzz=0 < "$prior/drivers.diff"
    if [[ $variant != configured ]]; then
        patch -s -d "$src" -p1 --fuzz=0 < "$here/$variant.diff"
    fi
done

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
        -Ibooter/shared -Ibooter/shared/include -I"$build/first" "$stage/reader.o" \
        "$build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c \
        "$build/lib/libcod-runtime.a" -o "$stage/reader"
}
compare_cod() {
    cp "$stage/$1.manifest" "$src/changes.manifest"
    (cd "$src" && "$stage/reader") 2> "$stage/storage" | python3 "$ed/rows.py" cod > "$stage/actual"
    sed 's/^error | 15 | "="$/error | 15 | "=" | "["/;s/^error | 343 | "frame" | "note" | "route"$/error | 347/' "$2" > "$stage/cod.expected"
    diff -u <(cat "$stage/cod.expected" "$stage/cod.expected") "$stage/actual"
    [[ $(cut -d, -f1 "$stage/storage" | tr -d '\n') == PNPNG ]]
    if [[ $1 == changes ]]; then
        printf '%s %s object=%s symbols=%s\n' "$variant" "$edit" "$(stat -c %s "$stage/reader.o")" \
            "$(nm --defined-only "$stage/reader.o" | awk '$2 ~ /^[tT]$/ { count++ } END { print count }')"
        cat "$stage/storage"
    fi
}

if [[ ${3:-} == --leaves ]]; then
    src=$root/static
    patch -s -d "$src" -p1 --fuzz=0 < "$here/copy-static.diff"
    cp "$src/Manifest.cod" "$stage/static.cod"
    for trial in inline bodyless; do
        cp "$stage/static.cod" "$src/Manifest.cod"
        patch -s -d "$src" -p1 --fuzz=0 < "$here/trials/$trial.diff"
        pattern='code 5)'
        if [[ $trial == bodyless ]]; then pattern='no implementation of this type-qualified method'; fi
        for mode in --check-declarations --run; do
            status=0
            "$tool" "$mode" "$src/Observe.cod" > "$stage/lost" 2>&1 || status=$?
            if [[ $status != 1 && $status != 2 ]] || ! grep -Fq "$pattern" "$stage/lost"; then
                cat "$stage/lost" >&2
                exit 1
            fi
        done
    done
    # Hold the expression fixed and change only the two type literals.
    sed 's/leaf(Frame)/leaf(Reference)/;t
         s/leaf(Reference)/leaf(Frame)/' "$stage/static.cod" > "$src/Manifest.cod"
    link_reader
    compare_cod order "$stage/order.expected"
    echo "Both profile limits and substituted leaf order matched"
    exit
fi
for edit in limits copy reorder; do
    patch -s -d "$base" --fuzz=0 -p1 < "$ed/$edit.diff"
    if [[ $edit == limits ]]; then
        files=(changes trivia)
        for ext in manifest expected; do head -15 "$ed/changes.$ext" > "$stage/changes.$ext"; done
    else
        files=(changes trivia group order)
        cp "$ed"/changes.{manifest,expected} "$stage/"
    fi
    if [[ ${3:-} != --counts ]]; then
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
    fi
    cp "$base/Reference.hs" "$stage/$edit.hs"
    cp "$base/Manifest.cod" "$stage/$edit.cod"
    for variant in configured mixed static; do
        src=$root/$variant
        if [[ $edit != limits ]]; then
            diff=$edit
            if [[ $edit == copy && $variant != configured ]]; then diff=copy-$variant; fi
            patch -s -d "$src" -p1 --fuzz=0 < "$here/$diff.diff"
        fi
        cp "$src/Manifest.cod" "$stage/$variant-$edit.cod"
        if [[ ${3:-} == --counts ]]; then continue; fi
        "$tool" --check-declarations "$src/Observe.cod"
        "$tool" --run "$src/Observe.cod" | python3 "$ed/probe.py" > "$stage/probe"
        diff -u "$ed/probe.expected" "$stage/probe"
        link_reader
        for file in "${files[@]}"; do compare_cod "$file" "$stage/$file.expected"; done
        if [[ $edit == copy ]]; then
            patch -s -d "$src" -p1 --fuzz=0 < "$here/flip.diff"
            link_reader
            compare_cod order "$stage/order.expected"
            cp "$stage/$variant-copy.cod" "$src/Manifest.cod"
            # Only a configured frame should observe the new argument.
            sed -i 's/maximum <- 65535:UInt64/maximum <- 3:UInt64/' "$src/Edits.cod"
            link_reader
            if [[ $variant == static ]]; then compare_cod order "$stage/order.expected"
            else compare_cod order "$stage/small"; fi
            sed -i 's/maximum <- 3:UInt64/maximum <- 65535:UInt64/' "$src/Edits.cod"
            echo "$variant single expression flip and caller policy passed"
        fi
    done
done
python3 "$here/counts.py" "$stage"
