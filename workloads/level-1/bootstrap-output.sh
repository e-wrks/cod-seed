#!/usr/bin/env bash
# After selfcheck, run one command through both the normal and diagnostic paths.
set -euo pipefail
cd "$(dirname "$(realpath "$0")")/../.."
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
source_file="$tmp/__main__.cod"
cp workloads/level-1/counted-range.cod "$source_file"
printf '%s\n' 9 4 0 20 > "$tmp/expected"

run_artifact() {
    build/bin/clang "$1" build/lib/libcod-runtime.a -o "$tmp/program"
    "$tmp/program" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
}

build/bin/cod-seed --translate "$source_file" --emit-bc "$tmp/range.bc"
run_artifact "$tmp/range.bc"
.deps/llvm/bin/llvm-dis "$tmp/range.bc" -o "$tmp/range.ll"
run_artifact "$tmp/range.ll"

printf '%s\n' 'proc bad() -> UInt64 { return false }' > "$tmp/bad.cod"
mkdir "$tmp/directory"
for driver in build/{bin,checked/bin}/cod-booter; do
    if "$driver" --emit-llvm "$source_file" 2>"$tmp/error"; then exit 1; fi
    grep -q -- '--emit-llvm SOURCE OUTPUT' "$tmp/error"
    "$driver" "$source_file" "$tmp/range.o"
    run_artifact "$tmp/range.o"
    dump="$tmp/checked IR.ll"
    rm -f -- "$dump"
    "$driver" --emit-llvm "$source_file" "$dump"
    run_artifact "$dump"
    cp "$dump" "$tmp/saved"
    if "$driver" --emit-llvm "$tmp/bad.cod" "$dump" 2>"$tmp/error"; then exit 1; fi
    grep -q 'return expects UInt64, got bool' "$tmp/error"
    cmp "$tmp/saved" "$dump"
    if "$driver" --emit-llvm "$source_file" "$tmp/directory" 2>"$tmp/error"; then exit 1; fi
    grep -q 'could not publish LLVM IR' "$tmp/error"
    if compgen -G "$tmp/directory.tmp.*" >/dev/null; then exit 1; fi
    echo "$driver matched direct and diagnostic execution and preserved output on rejection"
done
