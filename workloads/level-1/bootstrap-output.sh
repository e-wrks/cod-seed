#!/usr/bin/env bash
# After selfcheck, run one command through both the normal and diagnostic paths.
set -euo pipefail
cd "$(dirname "$(realpath "$0")")/../.."
tmp=$(realpath "$(mktemp -d)")
trap 'rm -r -- "$tmp"' EXIT
source_file="$tmp/__main__.cod"
cp workloads/level-1/counted-range.cod "$source_file"
printf '%s\n' 9 4 0 20 > "$tmp/expected"

run_artifact() {
    build/bin/clang -O1 "$1" build/lib/libcod-runtime.a -o "$tmp/program"
    "$tmp/program" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
}

build/bin/cod-seed --translate "$source_file" --emit-bc "$tmp/range.bc"
run_artifact "$tmp/range.bc"
.deps/llvm/bin/llvm-dis "$tmp/range.bc" -o "$tmp/range.ll"
run_artifact "$tmp/range.ll"

printf '%s\n' 'proc bad() -> UInt64 { return false }' > "$tmp/bad.cod"
printf '%s\n' 'using "os" exit;' 'exit(23:Int32);' > "$tmp/exit.cod"
mkdir "$tmp/directory" "$tmp/run"

check_dump() {
    local flag=$1 dump=$2 kind=$3
    if "$driver" "$flag" "$source_file" 2>"$tmp/error"; then exit 1; fi
    grep -q -- "$flag SOURCE OUTPUT" "$tmp/error"
    rm -f -- "$dump"
    "$driver" "$flag" "$source_file" "$dump"
    run_artifact "$dump"
    cp "$dump" "$tmp/saved"
    if "$driver" "$flag" "$tmp/bad.cod" "$dump" 2>"$tmp/error"; then exit 1; fi
    grep -q 'return expects UInt64, got bool' "$tmp/error"
    cmp "$tmp/saved" "$dump"
    if "$driver" "$flag" "$source_file" "$tmp/directory" 2>"$tmp/error"; then exit 1; fi
    grep -q "could not publish LLVM $kind" "$tmp/error"
    if compgen -G "$tmp/directory.tmp.*" >/dev/null; then exit 1; fi
}

# Observe the actual compiler input while it still belongs to the command.
cat > "$tmp/observe" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
level=
seen=no
for arg in "$@"; do
    case "$arg" in
        -O*) level=$arg ;;
        */command.bc) .deps/llvm/bin/llvm-dis "$arg" -o /dev/null; seen=yes ;;
    esac
done
[[ $level == -O1 && $seen == yes ]]
echo invoked >> "$observations"
exec build/bin/clang "$@"
SH
chmod +x "$tmp/observe"
export observations="$tmp/links"

hosted() {
    local expected=$1 status=0
    shift
    TMPDIR="$tmp/run" CC="$tmp/observe" "$driver" --run "$@" > "$tmp/actual" 2>"$tmp/error" || status=$?
    [[ $status == "$expected" ]] || { cat "$tmp/error" >&2; exit 1; }
    [[ -z $(ls -A "$tmp/run") ]]
}

for driver in build/{bin,checked/bin}/cod-booter; do
    "$driver" "$source_file" "$tmp/range.o"
    run_artifact "$tmp/range.o"
    check_dump --emit-llvm "$tmp/checked IR.ll" IR
    check_dump --emit-bc "$tmp/checked module.bc" bitcode
    .deps/llvm/bin/llvm-dis "$tmp/checked module.bc" -o /dev/null
    if "$driver" --emit-llvm --emit-bc "$source_file" 2>"$tmp/error"; then exit 1; fi
    grep -q 'usage:' "$tmp/error"

    : > "$observations"
    hosted 0 "$source_file"
    diff -u "$tmp/expected" "$tmp/actual"
    hosted 23 "$tmp/exit.cod"
    hosted 70 "$source_file" "$tmp/missing.o"
    grep -q 'cannot open native input' "$tmp/error"
    printf '%s\n' '#error rejected_native_input' > "$tmp/broken.c"
    hosted 1 "$source_file" "$tmp/broken.c"
    grep -q 'rejected_native_input' "$tmp/error"
    [[ ! -s "$tmp/actual" ]]
    hosted 1 "$tmp/bad.cod"
    grep -q 'return expects UInt64, got bool' "$tmp/error"
    [[ ! -s "$tmp/actual" && $(wc -l < "$observations") == 3 ]]
    echo "$driver matched object, text, bitcode and hosted execution, rejection and cleanup"
done
