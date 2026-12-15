#!/usr/bin/env bash
# The first invalid declaration must cost exactly one report.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
seed=$(realpath "$here/../../../build/bin/cod-seed")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/receivers.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cd "$stage"
check() {
    local status=0
    "$@" Heads.cod --max-diagnostics 2 > out 2>&1 || status=$?
    if ((status == 0 || status >= 8)) || ! grep -Fq "Heads.cod:2:$column:" out ||
       ! grep -Fq "write 'const $kind'" out || ! grep -Fq "Heads.cod:3:13:" out ||
       [[ $(grep -c 'Heads.cod:[23]:' out) != 2 ]]; then
        cat out >&2
        exit 1
    fi
}
for prefix in '' 'export ' 'default export '; do
    for kind in func proc; do
        column=$((${#prefix} + 6))
        cat > Heads.cod <<COD
data Fee { n:UInt64 }
$prefix$kind const Fee.read() -> UInt64 { return self.n }
export func const Fee.extra() -> UInt64 { return 0:UInt64 }
COD
        check "$seed" --parse
        check "$booter" --check-declarations
    done
done
echo 'Both readers retained the next head at a limit of two'
