#!/bin/bash
# The CoD checker makes both admission and lowering decisions.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
work=$(realpath "${1:?private build directory}")
input=${2:?declaration slice}
mode=${3:---run}
d=$(mktemp -d "$work/use.XXXXXXXX")
trap 'rm -r -- "$d"' EXIT
if ! "$work/base/build/pairs/check" <"$input" >"$d/body" 2>"$d/notes"; then
    cat "$d/notes" >&2
    exit 1
fi
if [[ -s $d/notes || ! -s $d/body ]]; then
    cat "$d/notes" >&2
    test ! -s "$d/body" || exit 1
    exit 8
fi
{ cat "$here/Support.inc"; if grep -q "make Step" "$d/body"; then cat "$here/Steps.inc"; fi; cat "$d/body"; } >"$d/Use.cod"
tool=$work/base/build/bin/cod-booter
case $mode in
    --lower) cat "$d/Use.cod" ;;
    --check-declarations|--run) "$tool" "$mode" "$d/Use.cod" ;;
    --emit-c-provider) "$tool" "$mode" "$d/Use.cod" "${4:?provider directory}" ;;
    --object) "$tool" "$d/Use.cod" "${4:?object file}" ;;
    *) exit 2 ;;
esac
