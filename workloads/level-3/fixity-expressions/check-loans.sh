#!/usr/bin/env bash
# Use the archived papers/examples/grammar-authoring expectations.
set -euo pipefail
booter=$(realpath "${1:?pass a cod-booter path}")
controls=$(realpath "${2:?pass the paper grammar-authoring directory}")
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
ulimit -s 65536
export TMPDIR="$stage"
src=$stage/workloads/level-3/input
mkdir -p "$src" "$stage/provider"
ln -s "$PWD/booter" "$stage/booter"
clang=$PWD/.deps/llvm/bin/clang

# Observe even the smaller resizes in the recovery runs. Keep markers off
# stdout so every emitted event can be compared with the original sequence.
"$clang" -DTRACE_MOVES -c "$here/observe_move.c" -o "$stage/move.o"
cat > "$stage/link" <<EOF
#!/bin/sh
exec "$clang" -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--wrap=mremap "\$@" "$stage/move.o"
EOF
chmod +x "$stage/link"
check() {
    "$booter" --check-declarations "$1"
    "$booter" --emit-c-provider "$1" "$stage/provider"
}
build() {
    check "$src/$1.cod"
    "$booter" "$src/$1.cod" "$stage/driver.o"
    "$stage/link" -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/driver.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/$1"
}

# Construction inside the supplier, before it, then before a forced move.
trial=$here/../transfer-manifest/authoring/trials
cp "$trial"/{CheckSpan,Spanned}.cod "$src/"
for path in original capture move mutable rebind; do
    if [[ $path == capture ]]; then patch -s -d "$src" -p1 --fuzz=0 < "$trial/capture.diff"; fi
    if [[ $path == move ]]; then
        sed -i 's/check()/check(width:UInt64)/;s/fresh_run(64:UInt64)/fresh_run(width)/;/^behave/d' "$src/CheckSpan.cod"
        printf 'behave @print(check(32:UInt64));\nbehave @print(check(64:UInt64));\n' >> "$src/CheckSpan.cod"
        cat > "$stage/growth" <<'COD'
array Growth[UInt64]:UInt8
proc expand(ref run:ParseSession in P) -> void where [owner P] {
    const ref growth = make Growth(1048576:UInt64, 7:UInt8) in P;
    assert growth[1048575:UInt64] == 7:UInt8
}
COD
        sed -i -e "1r $stage/growth" -e 's/next(span)/expand(run); next(span)/' "$src/Spanned.cod"
    fi
    if [[ $path == mutable ]]; then
        sed -i 's/const ref span = make/ref span = make/' "$src/Spanned.cod"
    elif [[ $path == rebind ]]; then
        sed -i -e '/    ref span = make/a\    const ref replacement = make ByteSpan in P { first <- first; past <- 7:UInt64 };' \
            -e 's/return continue_with/val accepted <- continue_with/' \
            -e 's/expand(run); next(span)/(span = replacement):void; expand(run); next(span)/' \
            -e '/val accepted <- continue_with/a\    assert span.past == 7:UInt64;\n    return accepted' "$src/Spanned.cod"
    fi
    check "$src/CheckSpan.cod"
    CC="$stage/link" "$booter" --run "$src/CheckSpan.cod" > "$stage/out" 2> "$stage/log" || { cat "$stage/log"; exit 1; }
    if [[ $path == move || $path == mutable || $path == rebind ]]; then
        end=1
        if [[ $path == rebind ]]; then end=7; fi
        diff -u <(printf '%s\n' "$end" "$end") "$stage/out"
        [[ $(grep -cx 'large move' "$stage/log") == 2 ]]
    else
        diff -u <(echo 1) "$stage/out"
    fi
    echo "span $path passed"
done

# Move only token construction, then separately inline the entire loop.
cp "$here"/*.cod "$src/"
python3 - "$src" <<'PY'
from pathlib import Path
import sys

folder = Path(sys.argv[1])
source = (folder / 'Depth.cod').read_text()
entry = source.index('proc parse_source')
start = source.index('    const ref token = make OperatorSpan in parsing', entry)
token = source[start:source.index('    const ref draft = make ResultSlot', start)]
call = '    parse_lines(rule, source, lines, run, issue, token, draft, file);'
assert source.count(call) == 1
formal = '    const ref captured_draft'
moved = source.replace(token, '').replace(formal, token.replace(' in parsing {', ' in P {') + formal)
(folder / 'Moved.cod').write_text(moved.replace(' ref token:OperatorSpan in P,', '').replace(call, call.replace(' token,', '')))
wrapper = source.index('proc parse_lines')
loop = source[source.index('    repeat_to_end', wrapper):source.index('\n}', wrapper)]
inline = source[:wrapper] + source[entry:].replace(call, loop.replace('captured_draft', 'draft') + ';')
(folder / 'Inline.cod').write_text(inline)
PY
for case in Depth Moved Inline; do
    for bits in 64 32; do
        sed "s/inspect(source, lines, 64:UInt64)/inspect(source, lines, $bits:UInt64)/" "$src/$case.cod" > "$src/Probe.cod"
        build Probe
        for depth in 0 1 16 1000; do
            python3 - "$depth" > "$stage/depth.cost" <<'PY'
import sys
n = int(sys.argv[1])
print('cost r = ' + 'f(' * n + 'x' + ')' * (n - 1) + '\ncost b = y' if n else 'cost m = f(g(x))+a+b^c^d')
PY
            (cd "$stage" && ./Probe > out 2> log) || { cat "$stage/log"; exit 1; }
            diff -u <(printf '%s\n' 5 10 20 30 40 50 60 1) "$stage/out"
            if ((depth >= 16)); then grep -q 'move' "$stage/log"; fi
            echo "$case $bits depth $depth, $(wc -l < "$stage/log") movement markers"
        done
    done
done

# Pin the output-argument reader. The current grammar uses a continuation
# result instead. Exercise the full table and both inheritance grammars.
reader=workloads/level-3/operator-declarations
git show 119ffe142f6c3e6ca23aac79755741aadb05b420:"$reader/Reader.cod" > "$src/Reader.cod"
python3 "$here/../pinned-clauses.py" "$src/Reader.cod"
for version in before after; do
    if [[ $version == after ]]; then
        git show 119ffe142f6c3e6ca23aac79755741aadb05b420:"$reader/inherit.diff" |
            python3 "$here/../pinned-clauses.py" |
            patch -s -d "$src" -p1 --fuzz=0
    fi
    sed '/val rank <- 0:UInt64;/d; /row.rank <- rank;/d; s/issue, rank, 1844/issue, row.rank, 1844/' \
        "$src/Reader.cod" > "$src/Projected.cod"
    grep -q 'issue, row.rank,' "$src/Projected.cod"
    sed '/if (!continue_with(() => {{$/ {N;N;/read_bounded_decimal/s/if (!continue_with(() => {{\n *\(read_bounded_decimal(.*)\):void\n *}}, run, issue)) return;/if (!\1) return;/;}' \
        "$src/Projected.cod" > "$src/Plain.cod"
    grep -q 'if (!read_bounded_decimal' "$src/Plain.cod"
    for case in Reader Projected Plain; do
        # Use nonzero sentinels so a zero store on overflow cannot pass.
        if [[ $case != Reader ]]; then
            sed -i '/^proc declaration(/,/^}/s/^    spaces(input, run);$/    row.end <- 71:UInt64; row.rank <- 73:UInt64; spaces(input, run);/' "$src/$case.cod"
        fi
        build "$case"
        python3 "$reader/render.py" "$stage/$case" "$controls/live.input" "$controls/fresh.input" > "$stage/out" 2> "$stage/log"
        diff -u "$controls/operators.expected" "$stage/out"
        python3 "$reader/render.py" "$stage/$case" "$controls/edit.input" > "$stage/out" 2> "$stage/log"
        diff -u "$controls/$version.expected" "$stage/out"
        # Raw trace includes the rank and both neighbouring fields even
        # on a missing opener or a failed decimal.
        end=0 rank=0
        if [[ $case != Reader ]]; then end=71 rank=73; fi
        printf 'infixl 3 +\n' > "$stage/sample"
        "$stage/$case" "$stage/sample" > "$stage/out" 2> "$stage/log"
        diff -u <(printf '%s\n' 1 9 1 1 40 0 0 6 9 0 0 "$end" 3 0 9) "$stage/out"
        printf 'infixr 18446744073709551616 (!)\n' > "$stage/sample"
        "$stage/$case" "$stage/sample" > "$stage/out" 2> "$stage/log"
        diff -u <(printf '%s\n' 1 27 0 0 6 27 0 0 "$end" "$rank" 1 9) "$stage/out"
        echo "rank $version $case passed"
    done
done
