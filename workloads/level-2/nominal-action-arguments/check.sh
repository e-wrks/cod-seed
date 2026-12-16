#!/usr/bin/env bash
# Run from the repository root after ./build.sh selfcheck.
set -euo pipefail
suite=workloads/level-2/nominal-action-arguments
build=${BUILD:-build}
if (( $# == 0 )); then set -- "$build/bin/cod-booter" "$build/checked/bin/cod-booter"; fi
booters=("$@")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp/provider"
cp "$suite"/ReportBase.cod workloads/level-2/saved-report-actions/Values.cod "$tmp/"
src=$suite/__main__.cod
testcase=$tmp/Test.cod
cp "$suite/Reports.cod" "$tmp/"
echo 'export type Summary =: UInt64;' > "$tmp/Other.cod"
positive=0
negative=0

accept() {
    local actual compiler
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$1"
        "$compiler" --emit-c-provider "$1" "$tmp/provider"
        actual=$("$compiler" --run "$1")
        if [[ ${actual//$'\n'/ } != "$2" ]]; then
            echo "$compiler $1 expected $2, got $actual" >&2
            exit 1
        fi
    done
    positive=$((positive + 1))
}

reject() {
    local compiler mode status
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider --run; do
            args=("$mode" "$testcase")
            if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/provider"); fi
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if (( status == 0 || status > 2 )) || ! grep -Fq "$1" "$tmp/log"; then
                echo "$compiler $mode expected rejection containing $1, got $status" >&2
                cat "$tmp/log" "$testcase" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

reports='1 33 171080 34 171099 1 33 171080 34 171099'
accept "$src" "$reports"
# Keep every binding while independently changing the calls and the type origins.
sed 's/file()/record(17:UInt64, 1080:Outcome)/' "$src" > "$tmp/Direct.cod"
accept "$tmp/Direct.cod" "$reports"
for input in "$src" "$tmp/Direct.cod"; do
    sed 's/audited_order(1080/checked(17:UInt64, 1080/' "$input" > "$testcase"
    accept "$testcase" "$reports"
done
sed 's/file()/for_order(1080:Outcome)/' "$src" > "$testcase"
accept "$testcase" "$reports"
sed -E 's/(action (for_order|file)):\[.* in desk =/\1 =/' "$src" > "$testcase"
accept "$testcase" "$reports"
for edit in 's/type Report =:/export type Report =:/' 's/type Report =:/type Report =/' \
            's/type Outcome =:/type Outcome =/' 's/type Report =: UInt64/type Summary =: UInt64; type Report = Summary;/' ; do
    sed "$edit" "$src" > "$testcase"
    accept "$testcase" "$reports"
done
sed 's|type Report =: UInt64|using "./Reports.cod" Summary as Report;|' "$src" > "$tmp/Imported.cod"
accept "$tmp/Imported.cod" "$reports"

# Require the original type at the use, including two different Summary declarations.
for input in "$src" "$tmp/Imported.cod"; do
    sed -e 's/behave @print(file():UInt64);/val received:Report <- file();\n    behave @print(received:UInt64);/' \
        -e 's/return audited_order(1080:Outcome, retained):UInt64/val result:Report <- audited_order(1080:Outcome, retained);\n    return result:UInt64/' \
        "$input" > "$tmp/Typed.cod"
    accept "$tmp/Typed.cod" "$reports"
    sed 's/received:Report/received:Outcome/' "$tmp/Typed.cod" > "$testcase"
    reject 'code 2)'
    sed 's/result:Report/result:Outcome/' "$tmp/Typed.cod" > "$testcase"
    reject 'code 2)'
    sed 's/received:Report/received:UInt64/' "$tmp/Typed.cod" > "$testcase"
    reject 'code 2)'
    sed -e '1i using "./Other.cod" Summary as Other;' -e 's/file:\[-> Report\]/file:[-> Other]/' "$input" > "$testcase"
    reject 'code 2)'
done

# A different numeric backing still uses the declared nominal type.
sed -e 's/type Report =: UInt64/type Report =: UInt32/' -e 's/):Report/):UInt32:Report/g' \
    -e 's/file():UInt64/file():UInt32:UInt64/' -e 's/, retained):UInt64/, retained):UInt32:UInt64/' \
    "$src" > "$testcase"
accept "$testcase" "$reports"

# The bound bits are independent. The base and remaining note are live at invocation.
sed -e '/action for_order:/i\    val chosen <- 17:UInt64;' -e 's/\$ 17:UInt64;/$ chosen;/' \
    -e '/behave @print(1:UInt64);/i\    (chosen <- 99:UInt64):void;' "$src" > "$testcase"
accept "$testcase" "$reports"
sed 's/effect @report_base <- 0/effect @report_base <- 9/' "$src" > "$testcase"
accept "$testcase" '1 33 171089 34 171108 1 33 171089 34 171108'
sed 's/1080:Outcome, retained/1080:Outcome, desk.note/' "$src" > "$testcase"
accept "$testcase" '1 33 171080 34 171170 1 33 171080 34 171170'
sed '/behave @print(file():UInt64);/c\    {{\n        effect @report_base <- 9:UInt64;\n        behave @print(file():UInt64)\n    }};' "$src" > "$testcase"
accept "$testcase" '1 33 171089 34 171099 1 33 171089 34 171099'
sed '/effect @report_base/d' "$src" > "$testcase"
reject 'symbol supply is unproved'
sed 's/audited_order(1080:Outcome/audited_order(1080:Report/' "$src" > "$testcase"
reject 'code 2)'
sed 's/1080:Outcome;/1080:Report;/' "$src" > "$testcase"
reject 'code 2)'
sed 's/file()/file(18:UInt64)/' "$src" > "$testcase"
reject 'code 9)'
sed 's/1080:Outcome, retained/1080:Outcome/' "$src" > "$testcase"
reject 'code 9)'
sed '/const ref retained = desk.note;/c\    own region other:Desk <- make region((96:UInt64 - width) -> ptr_bits) {\n        note = make AuditNote { surcharge <- 19:UInt64 }\n        padding = null\n    };\n    const ref retained = other.note;' "$src" > "$testcase"
reject 'code 6)'

# The same identity check applies to the ready action in a product field.
accept "$suite/Ticket.cod" 41
sed -e 's|./../saved-report-actions/Values.cod|./Values.cod|' \
    -e 's|type Report =: UInt64|using "./Reports.cod" Summary as Report;|' "$suite/Ticket.cod" > "$testcase"
accept "$testcase" 41
accept "$suite/Bill.cod" 41
accept workloads/level-2/monad-bundled.cod '37 37'
accept workloads/level-2/ready-formal-pack/__main__.cod '1 33 41 1 33 41'
accept workloads/level-2/captured-ready-actions/__main__.cod '0 33 171080 0 33 171080'
accept workloads/level-2/captured-reference-arguments/__main__.cod '38 38'
accept workloads/level-2/mixed-action-arguments/__main__.cod '37 37'
accept workloads/level-2/monad-action-mapping/__main__.cod '1 10 41 10 0 1 10 41 10 0'

# Observe a move between binding and invocation at each regional width.
for compiler in "${booters[@]}"; do
    "$compiler" "$src" "$tmp/desk.o"
    .deps/llvm/bin/clang "$tmp/desk.o" workloads/level-3/fixity-expressions/observe_move.c \
        -Wl,--wrap=mremap "$build/lib/libcod-runtime.a" -o "$tmp/desk"
    "$tmp/desk" > "$tmp/observed"
    diff -u <(printf '1\nresult region moved\n33\n171080\n34\n171099\n%.0s' 1 2) "$tmp/observed"
done
echo "$positive positive and $negative negative action cases in three modes plus observed moves on ${#booters[@]} compiler(s)"
