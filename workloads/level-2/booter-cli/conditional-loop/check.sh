#!/usr/bin/env bash
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
booter=$(realpath -- "${1:?usage: check.sh /path/to/cod-booter}")
scratch=$(mktemp -d "${TMPDIR:-/tmp}/cod-while.XXXXXXXX")
trap 'rm -f -- "$scratch/Rejected.cod"; rmdir -- "$scratch"' EXIT

for width in 32 64; do
    "$booter" --ptr-bits "$width" --check-declarations "$here/__main__.cod"
    actual=$("$booter" --ptr-bits "$width" --run "$here/__main__.cod")
    diff -u <(printf '41\n134234\n') <(printf '%s\n' "$actual")
done

reject_loop() {
    local output
    cat >"$scratch/Rejected.cod" <<COD
using symbol "std:io" @print;
proc rejected() -> UInt64 {
    $1;
    return 41:UInt64
}
behave @print(rejected());
COD
    if output=$("$booter" --check-declarations "$scratch/Rejected.cod" 2>&1) ||
       [[ "$output" != *"Rejected.cod:3:$2: error: $3"* ]]; then
        printf 'Unexpected result for %s\n%s\n' "$1" "$output" >&2
        exit 1
    fi
}

reject_loop 'while (1:UInt64) { break }' 5 'condition must have type bool'
reject_loop 'while (true) { break 1:UInt64 }' 20 'a while loop requires bare'
reject_loop 'while (true) { continue 1:UInt64 }' 20 'a while loop requires bare'
reject_loop 'while (true) { case true of { () -> { continue } } }' 43 'continue cannot cross a case body'
reject_loop 'while (true) { for (i in 0:UInt64 .. 3:UInt64) { break } }' 54 'no enclosing while'
reject_loop 'while (true) { defer { continue } }' 28 'no enclosing while'
