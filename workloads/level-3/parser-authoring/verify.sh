#!/bin/bash
# Replay against a seed-built private booter. Keep its library untouched.
set -euo pipefail
ulimit -c 0
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
build=$(realpath "${1:?private build directory}")
cd "$here/../../.."
level=$PWD/workloads/level-3
author=$level/transfer-manifest/authoring
direct=$level/declarative
sha256sum --quiet -c "$build/preserve"
tmp=$(mktemp -d "$build/grammar.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
export TMPDIR=$tmp
app=$tmp/workloads/level-3/manifest
lib=$tmp/lib/cod
tool=$tmp/bin/cod-booter
mkdir -p "$app" "$tmp/bin" "$tmp/lib"
ln -s "$build/booter" "$tmp/booter"
ln "$build/build/bin/cod-booter" "$tool"
ln -s "$build/build/bin/clang" "$tmp/bin/"
ln -s "$build/build/lib/"*.a "$tmp/lib/"
cp -a "$build/booter/library" "$lib"
cp "$level/private-profile/guarded/monad/__modu__.cod" "$lib/monad/Core.cod"
cp "$level/private-profile/guarded/pcl/Alternative.cod" "$lib/pcl/"
cp "$here"/pcl/*.cod "$lib/pcl/"
cp "$here"/monad/*.cod "$lib/monad/"
patch --batch --fuzz=0 -s -p1 -d "$lib" < "$here/passage.diff"
cp "$here"/{Tree,Edges}.cod "$app/"
bash "$here/reference.sh" "$tmp/hs"
ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$tmp/group" "$direct/Grouping.hs" -o "$tmp/groups"
diff -u <(printf '%s\n' '(1,1,"r")' '(1,1,"r")' '(1,2,"!")') <("$tmp/groups")
check() {
    local provider=$tmp/provider-$1
    mkdir "$provider"
    "$tool" --check-declarations "$app/$1.cod"
    "$tool" --emit-c-provider "$app/$1.cod" "$provider"
    test -s "$provider/cod_providers.c" && test -s "$provider/cod_providers.h" || exit 1
}
check Edges
"$tool" --run "$app/Edges.cod" > "$tmp/edges"
diff -u <(echo "9 10 20 30 1 1 114 10 20 30 1 2 33 20 109 121 50 51 52 41 1") <(paste -sd ' ' "$tmp/edges")
echo "Grouping and cancelled delivery passed"
link() {
    local name=$1
    local -a observer=()
    if [[ $name != nested ]]; then
        observer=("-Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve"
                  "$direct/observe_storage.c")
    fi
    check "$name"
    "$tool" "$app/$name.cod" "$tmp/$name.o"
    .deps/llvm/bin/clang -O1 "${observer[@]}" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first "$tmp/$name.o" build/first/cod_providers.c \
        booter/native/{path,source,source_use}_provider.c build/lib/libcod-runtime.a -o "$tmp/$name"
}
run() {
    cp "$2" "$app/changes.manifest"
    (cd "$app" && timeout 10 "$tmp/$1") > "$tmp/raw" 2> "$tmp/store"
}
edit() {
    patch --batch --fuzz=0 -s -d "$app" -p1 "${@:2}" < "$here/$1.diff"
}
# Start with the complete shipped example. Check the reverse and the
# forward patches against each other before building each full program.
cp "$here/Reader.cod" "$app/Reader.cod"
edit copy -R
edit limits -R
for name in base limits copy reorder reverse retry right small; do
    case "$name" in
        base) ;;
        limits) edit limits ;;
        copy) edit copy; cmp "$app/Reader.cod" "$here/Reader.cod" ;;
        retry) edit retry ;;
        *) cp "$here/Reader.cod" "$app/Reader.cod"; edit "$name" ;;
    esac
    cp "$app/Reader.cod" "$app/$name.cod"
    link "$name"
    for input in "$author"/{changes,trivia}.manifest "$direct/order.manifest" "$here"/{group,fields,visits}.manifest; do
        run "$name" "$input"
        python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
        "$tmp/hs/$name" "$input" | python3 "$author/rows.py" hs > "$tmp/expected"
        diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/actual"
        case "$name-$(basename "$input")" in
            copy-changes.manifest|copy-trivia.manifest) cmp "$tmp/expected" "${input%.manifest}.expected" ;;
            copy-order.manifest|retry-order.manifest) cmp "$tmp/expected" "$direct/order.expected" ;;
            reverse-order.manifest) cmp "$tmp/expected" "$direct/flipped.expected" ;;
            copy-group.manifest|right-group.manifest) head -1 "$tmp/expected" ;;
        esac
        if [[ $input == "$author/changes.manifest" ]]; then
            echo "$name object $(stat -c %s "$tmp/$name.o")"
            cat "$tmp/store"
        fi
    done
done
# Keep the input path lengths equal for the native object comparison.
# Change the grammar owner width independently of input, scratch and result.
git show ef2390bc6f519462031a0087fc1fc20276aab055:workloads/level-3/parser-authoring/Reader.cod > "$app/flat.cod"
sed 's/make region g:Grammar/make region(64:UInt64 -> ptr_bits) g:Grammar/' "$here/Reader.cod" > "$app/wide.cod"
for form in flat copy wide; do
    case "$form" in
        flat) root=G,32,1 ;;
        copy) root=G,32,4 ;;
        wide) root=G,64,8 ;;
    esac
    if [[ $form != copy ]]; then link "$form"; fi
    run "$form" "$author/changes.manifest"
    python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
    diff -u <(cat "$author/changes.expected" "$author/changes.expected") "$tmp/actual"
    diff -u <(printf '%s\n' P,32,8 N,32,4 P,64,16 N,64,8 "$root") <(cut -d, -f1-3 "$tmp/store")
    echo "$form .text $(size -A "$tmp/$form.o" | awk '$1 == ".text" {print $2}')"
    tail -1 "$tmp/store"
done

cp "$here/Reader.cod" "$app/Reader.cod"
edit visits
cp "$app/Reader.cod" "$app/visits.cod"
link visits
run visits "$here/visits.manifest"
trace="10 21 22 23 1 10 21 22 23 0 10 99 10 21 22 99 10 99 10 20 30 0 10 20 30 40 0 10 20 30 40 50 0"
diff -u <(echo "9 $trace $trace") <(paste -sd ' ' "$tmp/raw")

sed -e '/using symbol "pcl\/Boundary.cod" @reject/r '"$here"'/nested.inc' \
    -e '/    last <- entry.past/a\    if (run.state.published == 1) { nested(plan, "frame first [4]:ABCD") }' \
    "$here/Reader.cod" > "$app/nested.cod"
link nested
run nested "$here/fields.manifest"
python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
"$tmp/hs/copy" "$here/fields.manifest" | python3 "$author/rows.py" hs > "$tmp/outer"
diff -u <(for _ in 32 64; do head -1 "$direct/order.expected"; cat "$tmp/outer"; done) "$tmp/actual"
echo "Eight grammars on six inputs at both widths, visits and reentry passed"
# Vary the invocation and forwarding independently of the grammar edits.
sed 's/Parsing::action parse = plan/action parse = plan/' "$here/Reader.cod" > "$app/DirectView.cod"
sed 's/parse(target)/parse(target) where [S, P, N]/' "$here/Reader.cod" > "$app/Ordered.cod"
sed 's/action countedFrame = frameLength/action saved = frameLength\
        action again = saved\
        action countedFrame = again/' "$here/Reader.cod" > "$app/Forward.cod"
grep -Fxq '    action parse = plan' "$app/DirectView.cod"
grep -Fq 'parse(target) where [S, P, N]' "$app/Ordered.cod"
grep -Fq 'action countedFrame = again' "$app/Forward.cod"
for variant in Forward DirectView Ordered; do
    link "$variant"
    for input in "$author"/{changes,trivia}.manifest "$direct/order.manifest" "$here"/{group,fields,visits}.manifest; do
        run "$variant" "$input"
        python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
        "$tmp/hs/copy" "$input" | python3 "$author/rows.py" hs > "$tmp/expected"
        diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/actual"
    done
    echo "$variant object $(stat -c %s "$tmp/$variant.o")"
done
python3 -B "$here/costs.py" "$tmp"
python3 -B "$here/idioms.py" "$tool" "$app"
python3 -B "$here/negative.py" "$tool" "$app"
python3 -B "$here/parser-cap.py" "$tool" "$app"
sha256sum --quiet -c "$build/preserve"
