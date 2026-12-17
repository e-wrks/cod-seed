#!/bin/bash
# The CoD checker makes both admission and lowering decisions.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
work=$(realpath "${1:?private build directory}")
input=${2:?declaration slice}
export CHOICE_DRIVER=${3:?closed driver settings}
mode=${4:---run}
[[ $CHOICE_DRIVER =~ ^[12][12][01][01][012389][0189][01][012]$ ]] || exit 2
d=$(mktemp -d "$work/use.XXXXXXXX")
trap 'rm -r -- "$d"' EXIT
if ! "$work/base/build/choice/check" <"$input" >"$d/body" 2>"$d/notes"; then
    cat "$d/notes" >&2
    exit 1
fi
if [[ -s $d/notes || ! -s $d/body ]]; then
    cat "$d/notes" >&2
    test ! -s "$d/body" || exit 1
    exit 8
fi
cat "$here/Support.inc" "$d/body" >"$d/Use.cod"
cp "$here/Identity.cod" "$d"
tool=$work/trial/build/bin/cod-booter
case $mode in
    --lower) cat "$d/Use.cod" ;;
    --check-declarations|--run) "$tool" "$mode" "$d/Use.cod" ;;
    --emit-c-provider) "$tool" "$mode" "$d/Use.cod" "${5:?provider directory}" ;;
    --object) "$tool" "$d/Use.cod" "${5:?object file}" ;;
    *) exit 2 ;;
esac
