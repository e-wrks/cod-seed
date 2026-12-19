#!/usr/bin/env bash
# Cross-check direct clients of the staged library and the private scalar operator.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
level=$(dirname "$here")
build=$(realpath "${1:?private-profile build directory}")
cd "$level/../.."
ulimit -c 0
ulimit -s 65536
tmp=$(mktemp -d "$build/clients.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
export TMPDIR=$tmp
bash "$here/stage.sh" "$tmp"
tool=$tmp/bin/cod-booter
run() {
    (cd "$tmp" && "$tool" --run "$level/$1.cod") > "$tmp/out"
    diff -u <(echo "$2") <(paste -sd ' ' "$tmp/out")
    echo "$1 passed"
}
# The cursor and publication count cannot be substituted for the visible prefix.
mkdir "$tmp/rejected"
for count in published offset; do
    sed "s/run.state.visible <- 1:GrammarMark;/run.state.visible <- run.state.$count;/" "$here/Layers.cod" > "$tmp/Wrong.cod"
    for mode in --check-declarations --emit-c-provider --run; do
        args=()
        if [[ $mode == --emit-c-provider ]]; then args=("$tmp/rejected"); fi
        if "$tool" "$mode" "$tmp/Wrong.cod" "${args[@]}" > "$tmp/out" 2>"$tmp/error"; then exit 1; fi
        grep -Fq 'Wrong.cod:20:5: error: operand checking failed (code 2)' "$tmp/error"
        test ! -s "$tmp/out"
        test -z "$(ls -A "$tmp/rejected")"
    done
done
echo 'Both unbranded counts rejected'
run action-receivers/Grouping '0 2 0 2 33'
run action-receivers/Explicit 10
run declarative/Branches '3 2 3 1 2'
run composition/State '1 1 41'
run composition/Ticket '2 1 3 5 1 1 2 2 0 0 99 99 2 1 2 6 0 1 99 99 1 1 41'
run stored-expression-rule/__main__ '101 105 202 400 300 41 101 105 202 400 300 41 101 111 115 101 111 115'
run fixity-expressions/reusable-rule/CheckLabelledRefusal '800 41 800 41'
for input in fixity-expressions/Check{KeywordState,LineTrivia,OptionalCall,OptionalHints,TermChoice,LabelHints} \
        authored-operators/Check{BoundedDecimal,ExpressionBoundary} transfer-manifest/CheckCountedBytes; do
    run "$input" '1 1'
done
run transfer-manifest/CheckDependent 41
for form in entry/CheckEntry reject/Policies; do
    run transfer-manifest/authoring/$form '1 1 1 2 0 1 1 0 0 1 1'
done
run transfer-manifest/authoring/reject/Boundaries '31 32 31 33 17 41'

tool=$build/build/bin/cod-booter
run boolean-retry/Common '9 20 1 0 40 50 1'
run boolean-retry/Three '9 10 20 30 1 10 0'
# Visits include entry offset, then cleanup. Each schedule runs in both groupings.
visits='10 15 20 25 30 35'
expected=9
for result in "$visits 0 0 2 0 119 120 121 99" '10 15 117 0 99' '10 15 20 25 243 0 99' \
    '10 15 0 0 2 0 121 99' "$visits 0 0 2 0 119 121 99" "$visits 0 0 2 0 119 121 99" \
    "$visits 0 1 0 1 121 99" "$visits 0 1 0 1 121 99" "$visits 0 1 0 1 121 99" \
    "$visits 0 0 3 1 120 99"; do
    expected="$expected $result $result"
done
run choice-exits/Mixed "$expected"
sha256sum --quiet -c "$build/preserve"
