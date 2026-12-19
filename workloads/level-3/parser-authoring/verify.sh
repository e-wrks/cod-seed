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
bash "$here/stage.sh" "$build" "$tmp"
mkdir -p "$app"
cp "$here"/{Tree,Edges,ByteCount}.cod "$app/"
check() {
    local provider=$tmp/provider-$1
    mkdir "$provider"
    "$tool" --check-declarations "$app/$1.cod"
    "$tool" --emit-c-provider "$app/$1.cod" "$provider"
    test -s "$provider/cod_providers.c" && test -s "$provider/cod_providers.h" || exit 1
}
# Confirm the independent reference before accounting for the two intentional
# diagnostic differences. Keep the same expectation for both choice trees.
adjust() {
    local grammar=$1 input=${2##*/} path=$3
    if [[ $input == group.manifest ]]; then
        case $grammar in
            base|right) grep -Fxq 'error | 15 | "=" | "["' "$path" ;;
            reverse) grep -Fxq 'error | 0 | "copy" | "note" | "route"' "$path" ;;
            *) grep -Fxq 'error | 15 | "="' "$path" ;;
        esac
        sed -i '1cerror | 15 | "=" | "["' "$path"
    elif [[ $input == changes.manifest && $grammar != base && $grammar != limits ]]; then
        grep -Fxq 'error | 343 | "frame" | "note" | "route"' "$path"
        sed -i '/^error | 343 |/cerror | 347' "$path"
    fi
}
link() {
    local name=$1
    local -a observer=()
    if [[ $name != nested ]]; then
        observer=("-Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve"
                  "$direct/observe_storage.c")
    fi
    if [[ $name == one || $name == literal ]]; then
        observer+=("-Wl,--wrap=cod_lang_lexical_builder_create,--wrap=cod_lang_lexical_builder_finish"
                   "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc" "$here/observe_format.c")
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
# No reference program is needed to check a one-line limit change.
check ByteCount
"$tool" --run "$app/ByteCount.cod" > "$tmp/bytes"
diff -u <(echo "3 4 0 0 65535 18446744073709551615 1 0 2") <(paste -sd ' ' "$tmp/bytes")
sed 's/prepare_grammar(65535)/prepare_grammar(1)/' "$here/Reader.cod" > "$app/one.cod"
link one
run one "$here/frames.manifest"
sed '1cerror | 14 | !payload length exceeds 1 byte
3cerror | 56 | !payload length exceeds 1 byte' "$here/frames.expected" > "$tmp/one.expected"
python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
diff -u <(cat "$tmp/one.expected" "$tmp/one.expected") "$tmp/actual"
echo "Byte counts, singular limit and recovery passed"
if [[ ${2:-} == --byte-limit ]]; then
    # Supply the same text literally through the existing custom reader.
    sed 's/lexeme, byte_count,/lexeme, number, byte_count,/;
         s/byte_count(self.maximum, "payload length")/number(self.maximum, "payload length", "payload length exceeds 1 byte")/' \
        "$app/one.cod" > "$app/literal.cod"
    link literal
    for text in 'frame a [0]:' 'frame a []:' 'frame a [2]:xy'; do
        echo "$text" > "$tmp/sample"
        for program in literal one; do
            run "$program" "$tmp/sample"
            cp "$tmp/raw" "$tmp/$program.raw"
            grep '^[PNG],' "$tmp/store" > "$tmp/$program.regions"
            echo "$program $text $(tail -1 "$tmp/store")"
        done
        cmp "$tmp/literal.raw" "$tmp/one.raw"
        cmp "$tmp/literal.regions" "$tmp/one.regions"
    done
    sha256sum --quiet -c "$build/preserve"
    exit 0
fi

bash "$here/reference.sh" "$tmp/hs"
ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$tmp/group" "$direct/Grouping.hs" -o "$tmp/groups"
diff -u <(printf '%s\n' '(1,1,"r")' '(1,1,"r")' '(1,2,"!")') <("$tmp/groups")
check Edges
"$tool" --run "$app/Edges.cod" > "$tmp/edges"
diff -u <(echo "9 10 20 30 0 2 33 10 20 30 0 2 33 20 109 121 50 51 52 41 1") <(paste -sd ' ' "$tmp/edges")
echo "Grouping and cancelled delivery passed"
# Start with the complete shipped example. Check the reverse and the
# forward patches against each other before building each full program.
cp "$here/Reader.cod" "$app/Reader.cod"
edit copy -R
edit limits -R
for name in base limits copy reorder reverse right small; do
    case "$name" in
        base) ;;
        limits) edit limits ;;
        copy) edit copy; cmp "$app/Reader.cod" "$here/Reader.cod" ;;
        *) cp "$here/Reader.cod" "$app/Reader.cod"; edit "$name" ;;
    esac
    cp "$app/Reader.cod" "$app/$name.cod"
    link "$name"
    reference=$name
    if [[ $name == reverse ]]; then reference=retry; fi
    for input in "$author"/{changes,trivia}.manifest "$direct/order.manifest" "$here"/{group,fields,visits}.manifest; do
        run "$name" "$input"
        python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
        "$tmp/hs/$reference" "$input" | python3 "$author/rows.py" hs > "$tmp/expected"
        case "$name-$(basename "$input")" in
            copy-changes.manifest|copy-trivia.manifest) cmp "$tmp/expected" "${input%.manifest}.expected" ;;
            copy-order.manifest|reverse-order.manifest) cmp "$tmp/expected" "$direct/order.expected" ;;
            copy-group.manifest|right-group.manifest) head -1 "$tmp/expected" ;;
        esac
        adjust "$name" "$input" "$tmp/expected"
        diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/actual"
        if [[ $input == "$author/changes.manifest" ]]; then
            echo "$name object $(stat -c %s "$tmp/$name.o")"
            cat "$tmp/store"
        fi
    done
done
# The same plan must accept either common prefix and recover after a short body.
for name in copy reverse; do
    run "$name" "$here/frames.manifest"
    python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
    diff -u <(cat "$here/frames.expected" "$here/frames.expected") "$tmp/actual"
done
# Keep the input path lengths equal for the native object comparison.
# Change the grammar owner width independently of input, scratch and result.
sed 's/make region g:Grammar/make region(64:UInt64 -> ptr_bits) g:Grammar/' "$here/Reader.cod" > "$app/wide.cod"
for form in copy wide; do
    case "$form" in
        copy) root=G,32,4 ;;
        wide) root=G,64,8 ;;
    esac
    if [[ $form != copy ]]; then link "$form"; fi
    run "$form" "$author/changes.manifest"
    python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
    cp "$author/changes.expected" "$tmp/expected"
    adjust copy changes.manifest "$tmp/expected"
    diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/actual"
    diff -u <(printf '%s\n' P,32,8 N,32,4 P,64,16 N,64,8 "$root") <(cut -d, -f1-3 "$tmp/store")
    echo "$form .text $(size -A "$tmp/$form.o" | awk '$1 == ".text" {print $2}')"
    tail -1 "$tmp/store"
done

cp "$here/Reader.cod" "$app/Reader.cod"
edit visits
cp "$app/Reader.cod" "$app/visits.cod"
link visits
run visits "$here/visits.manifest"
trace="10 21 22 23 1 10 21 22 23 0 10 20 30 40 50 99 10 21 22 20 30 40 50 99 10 20 30 40 50 99 10 20 30 0 10 20 30 40 0 10 20 30 40 50 0"
diff -u <(echo "9 $trace $trace") <(paste -sd ' ' "$tmp/raw")

sed -e '/using symbol "pcl\/Boundary.cod" @reject/r '"$here"'/nested.inc' \
    -e '/    last <- entry.past/a\    if (run.state.published == 1) { nested(plan, "frame first [4]:ABCD") }' \
    "$here/Reader.cod" > "$app/nested.cod"
link nested
run nested "$here/fields.manifest"
python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
"$tmp/hs/copy" "$here/fields.manifest" | python3 "$author/rows.py" hs > "$tmp/outer"
diff -u <(for _ in 32 64; do head -1 "$direct/order.expected"; cat "$tmp/outer"; done) "$tmp/actual"
echo "Seven grammars on six inputs at both widths, visits and reentry passed"
# Vary the invocation and forwarding independently of the grammar edits.
sed 's/Parsing::action parse = plan/action parse = plan/' "$here/Reader.cod" > "$app/DirectView.cod"
sed 's/parse(target)/parse(target) where [S, P, N]/' "$here/Reader.cod" > "$app/Ordered.cod"
sed 's/action frame = (frameLength/action saved = frameLength\
        action again = saved\
        action frame = (again/' "$here/Reader.cod" > "$app/Forward.cod"
grep -Fxq '    action parse = plan' "$app/DirectView.cod"
grep -Fq 'parse(target) where [S, P, N]' "$app/Ordered.cod"
grep -Fq 'action frame = (again' "$app/Forward.cod"
for variant in Forward DirectView Ordered; do
    link "$variant"
    for input in "$author"/{changes,trivia}.manifest "$direct/order.manifest" "$here"/{group,fields,visits}.manifest; do
        run "$variant" "$input"
        python3 "$author/rows.py" cod < "$tmp/raw" > "$tmp/actual"
        "$tmp/hs/copy" "$input" | python3 "$author/rows.py" hs > "$tmp/expected"
        adjust copy "$input" "$tmp/expected"
        diff -u <(cat "$tmp/expected" "$tmp/expected") "$tmp/actual"
    done
    echo "$variant object $(stat -c %s "$tmp/$variant.o")"
done
python3 -B "$here/costs.py" "$tmp"
python3 -B "$here/idioms.py" "$tool" "$app"
python3 -B "$here/negative.py" "$tool" "$app"
python3 -B "$here/parser-cap.py" "$tool" "$app"
sha256sum --quiet -c "$build/preserve"
