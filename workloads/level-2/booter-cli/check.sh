#!/usr/bin/env bash
set -euo pipefail

source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
booter=$(realpath -- "${1:?usage: check.sh /path/to/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/cod-booter-cli.XXXXXXXX")
trap 'rmdir -- "$stage"' EXIT
probe="$source_dir/Probe.cod"
cd -- "$stage"

expect_error() {
    local expected_status=$1
    local expected_text=$2
    shift 2
    local status=0
    local output
    output=$("$booter" "$@" 2>&1) || status=$?
    if [[ "$status" != "$expected_status" || "$output" != *"$expected_text"* ]]; then
        printf 'Unexpected result (%s) for %s\n%s\n' "$status" "$*" "$output" >&2
        return 1
    fi
}

"$booter" --ptr-bits 32 --check-declarations "$probe"
"$booter" --ptr-bits 64 --graph-capacity 32m --string-table-cap 8K --check-declarations "$probe"
"$booter" --ptr-bits 0032 --graph-capacity 32M --string-table-cap 8k \
    --max-diagnostics 18446744073709551615 --check-declarations "$probe"
expect_error 64 'write --ptr-bits followed by 32 or 64 as a separate argument' --ptr-bits=32 --check-declarations "$probe"
expect_error 64 'write --ptr-bits followed by 32 or 64 as a separate argument' --ptr-bits= --check-declarations "$probe"
for attached in --project-git-url=example --project-stable-branch=main; do
    expect_error 64 'with separate nonempty values' "$attached" --check-declarations "$probe"
done
# Shorter strings and mismatches at the final required Rune remain operands.
for operand in --ru --pu --run! --ptr-bit --ptr-bits:32 --ptr-bits界32 --check-declarations-extra; do
    expect_error 7 "$operand: error: source open failed" --check-declarations "$operand"
done

for value in '' 0 1K １２ 18446744073709551616 18446744073709551617; do
    expect_error 64 '--max-diagnostics requires one positive integer' --max-diagnostics "$value" --check-declarations "$probe"
done
for value in 0K 1B 32Mi 32m1 32ｍ 9223372036854775808 9007199254740992K; do
    expect_error 64 '--graph-capacity requires one positive byte count' --graph-capacity "$value" --check-declarations "$probe"
done
expect_error 64 '--string-table-cap requires one positive entry count' --string-table-cap 1G --check-declarations "$probe"
expect_error 64 '--string-table-cap requires one positive entry count' --string-table-cap 18446744073709552K --check-declarations "$probe"
expect_error 64 '--ptr-bits requires one width of 32 or 64' --ptr-bits 33 --check-declarations "$probe"

tail_output=$("$booter" --run "$probe" -- --ptr-bits=96 --ru)
if [[ "$tail_output" != 1 ]]; then
    printf 'Unexpected hosted argument trace\n%s\n' "$tail_output" >&2
    exit 1
fi

generator="$source_dir/generator/__main__.cod"
generic_generator="$source_dir/generator/GenericPairClient.cod"
generator_trace=$'101\n102\n104\n105\n41\n101\n102\n104\n41\n101\n102\n103\n104\n105\n41\n202\n203\n205\n206\n203\n208\n301\n302\n41\n41'
for width in 32 64; do
    "$booter" --ptr-bits "$width" --check-declarations "$generator"
    output=$("$booter" --ptr-bits "$width" --run "$generator")
    if [[ "$output" != "$generator_trace" ]]; then
        printf 'Unexpected labelled generator trace at %s bits\n%s\n' "$width" "$output" >&2
        exit 1
    fi
    "$booter" --ptr-bits "$width" --check-declarations "$generic_generator"
    output=$("$booter" --ptr-bits "$width" --run "$generic_generator" -- a)
    if [[ "$output" != $'41\n41' ]]; then
        printf 'Unexpected generic generator result at %s bits\n%s\n' "$width" "$output" >&2
        exit 1
    fi
done
printf 'Booter CLI option and application argument checks passed\n'
