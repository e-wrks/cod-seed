#!/usr/bin/env bash
# Usage: bash check.sh path/to/papers/examples/dependent-rules [cod-booter] [--extra|--counts]
set -euo pipefail
controls=$(realpath "${1:?supply the dependent-rules directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."

ed=$here/../transfer-manifest/authoring
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
build=${BUILD:-build}
tool=$(realpath "${2:-$build/checked/bin/cod-booter}")
ulimit -s 65536
src=$stage/workloads/level-3/client
base=$stage/workloads/level-3/control
mkdir -p "$src" "$base"
ln -s "$PWD/booter" "$stage/booter"
git archive 16e6c8e workloads/level-3/transfer-manifest | tar -xC "$base" --strip-components=3
python3 "$here/../pinned-clauses.py" "$base"
# The archived control predates the declaration introducer. Keep call-site where intact.
sed -i -E 's/where \[((const )?owner )/∀[\1/g' "$base"/*.cod
cp "$ed"/{Edits,Observe}.cod "$base/"
cp "$ed"/{Edits,Observe}.cod "$ed"/../{FrameReference,Route,ManifestTokens}.cod "$src/"
cp "$ed/reject/Reject.cod" "$ed/views/dynamic/InlineFrame.cod" "$src/"
cp "$here"/{Manifest,Alternatives}.cod "$src/"
patch -s -d "$src" --fuzz=0 -p1 < "$here/drivers.diff"
if [[ ${3:-} == --counts ]]; then
    python3 "$here/counts.py" "$base" "$src" "$ed" "$here"
    exit
fi

printf 'frame dispatch ?\ncopy dispatch from notice\n' > "$stage/group.manifest"
printf 'error | 15 | "="\nalias | 17 | 42 | 22 | 30 | 36 | 42\n' > "$stage/group.expected"
sed 's/"="/"=" | "["/' "$stage/group.expected" > "$stage/right.expected"
link_reader() {
    local dir=$1
    "$tool" --check-declarations "$dir/Edits.cod"
    "$tool" "$dir/Edits.cod" "$stage/client.o"
    .deps/llvm/bin/clang -O1 -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve \
        "$here/observe_storage.c" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -I"$build/first" "$stage/client.o" \
        "$build/first/cod_providers.c" booter/native/{path,source,source_use}_provider.c \
        "$build/lib/libcod-runtime.a" -o "$stage/client"
    echo "$edit $(basename "$dir") object bytes $(stat -c %s "$stage/client.o") text symbols $(nm --defined-only "$stage/client.o" | awk '$2 ~ /^[tT]$/ { count++ } END { print count }')"
}
check_reader() {
    local dir=$1 repeat=$2 file expected
    "$tool" --check-declarations "$dir/Observe.cod"
    "$tool" --run "$dir/Observe.cod" | python3 "$ed/probe.py" > "$stage/probe"
    diff -u "$ed/probe.expected" "$stage/probe"
    link_reader "$dir"
    for file in "${files[@]}"; do
        expected=$stage/$file.expected
        if [[ $file == group ]]; then expected=$stage/right.expected; fi
        sed 's/^error | 343 | "frame" | "note" | "route"$/error | 347/' "$expected" > "$stage/cod.expected"
        expected=$stage/cod.expected
        cp "$stage/$file.manifest" "$dir/changes.manifest"
        (cd "$dir" && "$stage/client") 2> "$stage/storage" | python3 "$ed/rows.py" cod > "$stage/actual"
        if [[ $file == changes ]]; then
            order=$(cut -d, -f1 "$stage/storage" | tr -d '\n')
            if (( repeat == 1 )); then [[ $order == PNG ]]; else [[ $order == PNPNG ]]; fi
            cat "$stage/storage"
        fi
        if (( repeat == 1 )); then
            diff -u "$expected" "$stage/actual"
        else
            diff -u <(cat "$expected" "$expected") "$stage/actual"
        fi
    done
    echo "$edit $(basename "$dir") matched the probes and ${files[*]} on $repeat run(s)"
}
check_order() {
    cp "$here/order.manifest" "$src/changes.manifest"
    (cd "$src" && "$stage/client") 2> "$stage/storage" | python3 "$ed/rows.py" cod > "$stage/order"
    diff -u <(cat "$here/$1.expected" "$here/$1.expected") "$stage/order"
}
reject() {
    local status mode
    for mode in --check-declarations --run; do
        status=0
        "$tool" "$mode" "$1" > "$stage/rejection" 2>&1 || status=$?
        if (( status != 1 && status != 2 )) || ! grep -Fq "$2" "$stage/rejection"; then
            cat "$stage/rejection" >&2
            exit 1
        fi
    done
}
ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/grouping" "$here/Grouping.hs" -o "$stage/group"
diff -u <(printf '%s\n' '(1,1,"r")' '(1,1,"r")' '(1,2,"!")') <("$stage/group")

cp "$here"/{Map,Payload}.cod "$src/"
run() {
    local driver=$1
    shift
    "$tool" --check-declarations "$driver"
    "$tool" --run "$driver" > "$stage/out"
    diff -u <(printf '%s\n' "$@") "$stage/out"
}
extra() {
    local edit=placement
    files=(changes trivia group)
    cp "$ed"/{changes,trivia}.{manifest,expected} "$stage/"
    patch -s -d "$src" --fuzz=0 -p1 < "$here/copy.diff"
    patch -s -d "$src" --fuzz=0 -p1 < "$here/lexical.diff"
    check_reader "$src" 2

    patch -s -R -d "$src" --fuzz=0 -p1 < "$here/lexical.diff"
    patch -s -d "$src" --fuzz=0 -p1 < "$here/trials/factory.diff"
    if "$tool" --check-declarations "$src/Observe.cod" > "$stage/error" 2>&1; then
        echo "Recheck the regional factory limit" >&2
        exit 1
    fi
    grep -F 'code 5)' "$stage/error"
    "$tool" --run "$src/Observe.cod" | python3 "$ed/probe.py" > "$stage/factory"
    diff -u "$ed/probe.expected" "$stage/factory"
    run "$here/trials/Leaf.cod" 11 29
    reject "$here/trials/Dispatch.cod" "code 2)"
    reject "$here/trials/Lexical.cod" 'code 5)'
    reject "$here/trials/Mismatch.cod" 'code 2)'
    patch -s -d "$src" --fuzz=0 -p1 < "$here/trials/outer.diff"
    # The historical edit also inlines expect and moves the mapper.
    reject "$src/Payload.cod" 'Payload.cod:36:5: error: operand checking failed (code 5)'
    sed -i '/^data Body/i proc colon() -> void { expect(@ctx.run, @ctx.source, @ctx.issue, ":") }
s/^    expect(@ctx.run, @ctx.source, @ctx.issue, ":");/    colon();/' "$src/Payload.cod"
    run "$src/Payload.cod" 2 1 3 5 1 1 2 2 0 0 99 99 2 1 2 6 0 1 99 99
    echo 'Forwarded placement, mismatched action, direct lexical actions and factory controls matched'
}
if [[ ${3:-} == --extra ]]; then
    extra
    exit
fi

run "$src/Payload.cod" 2 1 3 5 1 1 2 2 0 0 99 99 2 1 2 6 0 1 99 99
run "$here/Branches.cod" 3 2 3 1 2
run "$here/Booleans.cod" 0 1 1
run "$here/trials/Terms.cod" 41
run "$here/trials/Named.cod" 2
reject "$here/trials/Direct.cod" 'code 12)'
reject "$here/trials/Overload.cod" 'source read failed'
reject "$here/trials/Unbound.cod" 'name binding failed (code 6)'
echo 'Grouping, Boolean results, retry, reentry, mapping, type terms and profile limits matched'

cp "$ed"/trivia.{manifest,expected} "$stage/"
for edit in limits copy reorder; do
    patch -s -d "$base" --fuzz=0 -p1 < "$ed/$edit.diff"
    if [[ $edit == limits ]]; then
        files=(changes trivia)
        for ext in manifest expected; do head -15 "$ed/changes.$ext" > "$stage/changes.$ext"; done
    else
        files=(changes trivia group)
        cp "$ed"/changes.{manifest,expected} "$stage/"
        patch -s -d "$src" --fuzz=0 -p1 < "$here/$edit.diff"
    fi
    ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/$edit" \
        "$base/Reference.hs" -o "$stage/reference"
    for file in "${files[@]}"; do
        "$stage/reference" "$stage/$file.manifest" | python3 "$ed/rows.py" hs > "$stage/rows"
        diff -u "$stage/$file.expected" "$stage/rows"
    done
    check_reader "$base" 1
    check_reader "$src" 2
    if [[ $edit == copy ]]; then
        cp "$src/Manifest.cod" "$stage/configured"
        patch -s -d "$src" --fuzz=0 -p1 < "$here/mixed.diff"
        echo 'Materialize two type literals alongside the three configured receivers'
        check_reader "$src" 2
        sed -i 's/choose(Note, frame, reference, CopyReference/choose(CopyReference, frame, reference, Note/' "$src/Manifest.cod"
        reject "$src/Observe.cod" 'code 2)'
        cp "$stage/configured" "$src/Manifest.cod"
        patch -s -d "$src" --fuzz=0 -p1 < "$here/static.diff"
        echo 'Check the complete term and its closed implementation'
        check_reader "$src" 2
        check_order order
        "$stage/reference" "$here/order.manifest" | python3 "$ed/rows.py" hs > "$stage/order"
        diff -u "$here/order.expected" "$stage/order"

        sed 's/inlineFrame first <|> frameReference first/frameReference first <|> inlineFrame first/' \
            "$base/Reference.hs" > "$stage/Flipped.hs"
        ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/flip" \
            "$stage/Flipped.hs" -o "$stage/flipped"
        "$stage/flipped" "$here/order.manifest" | python3 "$ed/rows.py" hs > "$stage/order"
        diff -u "$here/flipped.expected" "$stage/order"

        sed -i 's/choose(Note, ReadFrame), ReadReference/choose(Note, ReadReference), ReadFrame/' "$src/Manifest.cod"
        reject "$src/Observe.cod" 'code 2)'
        sed -i 's/Note,ReadFrame\],ReadReference/Note,ReadReference],ReadFrame/' "$src/Manifest.cod"
        link_reader "$src"
        check_order order
        sed -i 's/note, inline), alias/note, alias), inline/' "$src/Manifest.cod"
        link_reader "$src"
        check_order order
        echo 'Reversing the action still accepted both frame forms'
        mv "$stage/configured" "$src/Manifest.cod"
    fi
done
