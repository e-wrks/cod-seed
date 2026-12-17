#!/bin/bash
# Assemble the closed comparison only after the public contracts agree.
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?private build directory}")
input=${2:?client}
mode=${3:---run}
relay=${RELAY:-$here/Relay.cod}
dir=$(mktemp -d "$w/use.XXXXXXXX")
trap 'rm -r -- "$dir"' EXIT
{ cat "$input"; echo; cat "$relay"; } > "$dir/source"
if ! "$w/base/build/kinds/check" <"$dir/source" >"$dir/Use.cod" 2>"$dir/notes"; then
    cat "$dir/notes" >&2
    exit 1
fi
if [[ -s $dir/notes || ! -s $dir/Use.cod ]]; then
    cat "$dir/notes" >&2
    test ! -s "$dir/Use.cod" || exit 1
    exit 8
fi
tool=$w/base/build/bin/cod-booter
case $mode in
    --lower) cat "$dir/Use.cod" ;;
    --check-declarations|--run) "$tool" "$mode" "$dir/Use.cod" ;;
    --emit-c-provider) "$tool" "$mode" "$dir/Use.cod" "${4:?provider directory}" ;;
    --object) "$tool" "$dir/Use.cod" "${4:?object file}" ;;
    *) exit 2 ;;
esac
