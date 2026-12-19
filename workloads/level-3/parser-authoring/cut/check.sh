#!/bin/bash
# Use the actual bind, choice and line recovery from the manifest reader.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
build=$(realpath "${1:?private-profile build}")
cd "$here/../../../.."
tmp=$(mktemp -d "$build/cut.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
export TMPDIR=$tmp
bash "$here/../stage.sh" "$build" "$tmp"
tool=$tmp/bin/cod-booter
cp "$here"/{Frames,Nested,Free}.cod "$tmp/"
check() {
    local name=$1
    mkdir "$tmp/$name"
    "$tool" --check-declarations "$tmp/$name.cod"
    "$tool" --emit-c-provider "$tmp/$name.cod" "$tmp/$name"
    test -s "$tmp/$name/cod_providers.c" && test -s "$tmp/$name/cod_providers.h" || exit 1
    timeout 60 "$tool" --run "$tmp/$name.cod" > "$tmp/events"
    diff -u <(echo "$2") <(paste -sd ' ' "$tmp/events")
    echo "$name  $2"
}

# Each step prints its pending or delivered word in cleanup. Recovery prints
# the byte offset. The last pair counts accepted rows and registered errors.
normal='41 9 2 41 40 1 2 2'
check Frames "$normal"
source=$here/Frames.cod
sed 's/frame <|> alias <|> raw/frame <|> (alias <|> raw)/' "$source" > "$tmp/Right.cod"
check Right "$normal"
sed 's/frame <|> alias <|> raw/alias <|> frame <|> raw/' "$source" > "$tmp/Reverse.cod"
check Reverse "$normal"
sed 's/alias <|> frame <|> raw/alias <|> (frame <|> raw)/' "$tmp/Reverse.cod" > "$tmp/ReverseRight.cod"
check ReverseRight "$normal"
sed '/^    cut()/d' "$source" > "$tmp/Retry.cod"
check Retry '0 2 0 1 4 0'
sed '/^    token("frame a \[")$/{N;s/token("frame a \[")\n    cut()/token("frame a ")\n    cut()\n    token("[")/;}' "$source" > "$tmp/Early.cod"
check Early '41 9 41 22 41 40 1 1 3'

# A previous miss at 10 cannot mask the selected error at 9.
sed '/^    token("frame a =")/i\    token("frame a [x")\n    token("?")' "$tmp/Reverse.cod" > "$tmp/Selected.cod"
check Selected '41 9 0 41 40 1 2 2'
sed 's/frame a = old/frame a = bad/' "$source" > "$tmp/Alias.cod"
check Alias '41 9 41 23 41 40 1 1 3'

# A new choice starts after the cut. Its own x miss permits z.
sed -e 's/read_lines, token/read_lines, combine, token/' \
    -e 's/{ token("x") }/{ combine(() => {{ token("z") }}) {{ token("x") }} }/' \
    -e 's/:q\\n/:z\\n/' "$source" > "$tmp/Later.cod"
check Later '41 9 2 1 1 3 1'
# Both later children miss. The earlier choice still cannot try raw.
sed 's/:z/:q/;s/token("z")/behave @print(27); token("x")/' "$tmp/Later.cod" > "$tmp/Exhaust.cod"
check Exhaust '41 9 2 27 41 40 1 2 2'
sed 's/frame a = old/plain a = old/; s/frame a \[1\]:q/frame a [0]: /; s/frame a \[1\]:x/plain a [1]:x/' "$source" > "$tmp/Reset.cod"
check Reset '41 9 0 1 0 3 1'

sed '/^    val n <-/i\    defer { behave @print(15) }
     /^    token(":")/i\    defer { behave @print(25) }' "$source" > "$tmp/Cleanup.cod"
check Cleanup '15 41 9 2 15 25 41 40 15 25 1 2 2'
sed 's/during, token/during, cut, token/;s/try { token("a");/try { token("a"); cut();/' "$here/../Edges.cod" > "$tmp/Fault.cod"
check Fault '9 10 20 30 0 2 33 10 20 30 0 2 33 20 109 121 50 51 52 41 1'

check Nested '4 0 3 1'
check Free '1 2 0'
# A committed successful zero is a result, distinct from the catch-all.
sed -e 's/return 2$/return 0/' -e 's/Raw.(())() -> UInt64 { return 0 }/Raw.(())() -> UInt64 { return 3 }/' \
    -e 's/if (id == 0)/if (id == 3)/' "$source" > "$tmp/Zero.cod"
check Zero '41 9 0 41 40 1 2 2'

# Remove each protection in a disposable copy. The stated traces are wrong
# answers that distinguish the isolation of the mark and the rejection destination.
boundary=$tmp/lib/cod/pcl/Boundary.cod
sed '/^    if (prior) {$/,/^    }$/d' "$here/Nested.cod" > "$tmp/Shared.cod"
choice=$tmp/lib/cod/pcl/Choice.cod
cp "$choice" "$tmp/original"
sed '/^    defer { (session.cuts <- cuts):void };/d' "$tmp/original" > "$choice"
check Shared '3 1 3 1'
mv "$tmp/original" "$choice"
cat >> "$boundary" <<'COD'
export proc unguarded(here step() -> void) -> void {
    during(@active.source, @active.lines, @active.run, @active.issue) {{ step() }}
}
COD
sed 's/during, item,/during, item, unguarded,/; s/^        item() {{$/        unguarded() {{/' \
    "$tmp/Shared.cod" > "$tmp/NoGuard.cod"
check NoGuard '4 0 1 0'

# Keep the live session requirement and the compiler limits behind the
# place alias visible independently of the executable controls.
reject() {
    local name=$1 mode
    mkdir "$tmp/$name"
    for mode in --check-declarations --emit-c-provider --run; do
        args=("$mode" "$tmp/$name.cod")
        if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/$name"); fi
        if "$tool" "${args[@]}" > "$tmp/out" 2>&1; then exit 1; fi
        grep -Fq "$2" "$tmp/out" || { cat "$tmp/out"; exit 1; }
        test -z "$(ls -A "$tmp/$name")"
    done
    echo "$name  $2"
}
printf 'using "pcl/Boundary.cod" cut;\nproc test() -> void { cut() }\ntest();\n' > "$tmp/Missing.cod"
reject Missing 'Missing.cod:3:1: error: this scalar symbol supply is unproved'
# Keep each annotation as an independent control on the real session.
src=$here/../pcl/Boundary.cod
for variant in Explicit Default Typed; do
    case $variant in
        Explicit) sed 's/^    var cuts ->/    val var cuts ->/' "$src" ;;
        Default) sed '/^export proc cut()/i default UInt64;' "$src" ;;
        Typed) sed 's/^    cuts <-:+ 1$/    cuts <-:+ 1:UInt64/' "$src" ;;
    esac > "$boundary"
    cp "$tmp/Free.cod" "$tmp/$variant.cod"
    check "$variant" '1 2 0'
done
line=$(grep -nF '    var cuts -> @active.run.cuts' "$src" | cut -d: -f1)
sed '/^    var cuts ->/d;s/^    cuts <-:+ 1$/    @active.run.cuts <-:+ 1/' "$src" > "$boundary"
cp "$tmp/Free.cod" "$tmp/Direct.cod"
reject Direct "Boundary.cod:$line:5: error: selected transfer form is outside the supported compiler profile"
sed 's/^    var cuts ->/    ref var cuts ->/' "$src" > "$boundary"
cp "$tmp/Free.cod" "$tmp/RefSlot.cod"
reject RefSlot "Boundary.cod:$line:9: error: source read failed (code 19)"
cp "$src" "$boundary"
python3 -B "$here/inference.py" "$tool" "$tmp"
sha256sum --quiet -c "$build/preserve"
