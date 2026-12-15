#!/usr/bin/env bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/path-scope.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cd "$stage"
sed '/probe(width, 5:UInt64, (StayAtRoot/c\    {{\n        effect @fs_root_parent <- StayAtRoot:RootParentMode;\n        if (inspect(width, 5:UInt64) != 5:UInt64) return 12:UInt64\n    }};' "$here/CheckPolicy.cod" > Missing.cod
sed '/return 12:UInt64/s/$/;\n        return 0:UInt64/' Missing.cod > Complete.cod
sed '/^    {{/i\    val got <- 0:UInt64;
     /return 12:UInt64/c\        (got <- inspect(width, 5:UInt64)):void
     /^    }};/a\    if (got != 5:UInt64) return 12:UInt64;' Missing.cod > Local.cod
for driver in Local Complete; do
    "$booter" --check-declarations "$driver.cod"
    "$booter" --run "$driver.cod" > result
    diff -u <(printf '41\n41\n') result
done
for mode in --check-declarations --run; do
    status=0
    "$booter" "$mode" Missing.cod > result 2>&1 || status=$?
    if ((status != 1 && status != 2)) || ! grep -q 'Missing.cod:41:5:.*without returning a required value' result; then
        cat result >&2
        exit 1
    fi
done
