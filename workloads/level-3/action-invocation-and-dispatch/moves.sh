#!/bin/bash
set -euo pipefail
here=$(realpath "$(dirname "$0")/invocation")
tool=$(realpath "$1")
scratch=$(mktemp -d)
trap 'rm -r -- "$scratch"' EXIT
for name in Pending Moved Storage Saved Bridge; do
    "$tool" "$here/$name.cod" "$scratch/action.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        workloads/level-3/fixity-expressions/observe_move.c \
        "$scratch/action.o" "$here/../reserve.c" -Wl,--wrap=cod_lang_region_reserve build/lib/libcod-runtime.a -o "$scratch/action"
    "$scratch/action" >"$scratch/output" 2>"$scratch/moves"
    count=$(grep -c '^large move$' "$scratch/moves")
    echo "$name moves $count" $(cat "$scratch/output")
    if [[ $name == Pending || $name == Moved ]]; then
        test "$count" = 8
        diff -u <(printf '%s\n' 41 1 41 41 1 41) "$scratch/output"
    elif [[ $name == Bridge ]]; then
        test "$count" = 1
        diff -u <(printf '%s\n' 17 17 17 43 43 17 43 0 17 43 17 43 43 0 43 43) "$scratch/output"
    else
        test "$count" = 1
        diff -u <(printf '%s\n' 41) "$scratch/output"
    fi
    grep "^requests " "$scratch/moves"
    size "$scratch/action.o" | awk 'NR==2 {print "text", $1, "data", $2, "bss", $3}'
done
