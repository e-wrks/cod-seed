#!/usr/bin/env bash
# Run from the repository root after ./build.sh selfcheck.
set -euo pipefail
suite=workloads/level-2/ordering-enum
build=${BUILD:-build}
seed=$build/bin/cod-seed
runtime=$build/lib/libcod-runtime.a
clang=.deps/llvm/bin/clang
if (( $# == 0 )); then set -- "$build/bin/cod-booter" "$build/checked/bin/cod-booter"; fi
booters=("$@")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
mkdir "$tmp"/{provider,seed}
cp "$suite"/{Order,Mark}.cod "$tmp/"
main=$tmp/__main__.cod
positive=0
negative=0

expect_lines() {
    local output
    output=$("${@:2}")
    if [[ ${output//$'\n'/ } != "$1" ]]; then
        printf '%s expected %s, got %s\n' "${*:2}" "$1" "$output" >&2
        exit 1
    fi
}

check_booters() {
    local compiler
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$1"
        "$compiler" --emit-c-provider "$1" "$tmp/provider"
        expect_lines "$2" "$compiler" --run "$1"
    done
}

check_command() {
    "$seed" --translate "$main" --emit-llvm "$tmp/result.ll"
    "$clang" "$tmp/result.ll" "$runtime" -o "$tmp/result"
    expect_lines "$1" "$tmp/result"
    check_booters "$main" "$1"
    positive=$((positive + 1))
}

reject() {
    local compiler mode status
    local -a args
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --emit-c-provider --run; do
            args=("$mode" "$1")
            if [[ $mode == --emit-c-provider ]]; then args+=("$tmp/provider"); fi
            rm -f "$tmp/provider"/cod_providers.{h,c}
            status=0
            "$compiler" "${args[@]}" > "$tmp/log" 2>&1 || status=$?
            if [[ $status != 1 && $status != 2 && $status != 8 ]] ||
                ! grep -Fq "$2" "$tmp/log" || [[ -e $tmp/provider/cod_providers.c ]]; then
                printf '%s %s %s expected %s\n' "$compiler" "$mode" "$1" "$2" >&2
                cat "$tmp/log" >&2
                exit 1
            fi
        done
    done
    negative=$((negative + 1))
}

# Keep the same imported result domain through each subject expression.
source=$suite/__main__.cod
cp "$source" "$main"
check_command '41 1 2 3 42 1 71'
sed 's/case compare(/case local_order(/' "$source" > "$main"
check_command '41 1 2 3 42 1 71'
sed 's/return case compare(n, 4:UInt64) of/val answer <- compare(n, 4:UInt64); return case answer of/' "$source" > "$main"
check_command '41 1 2 3 42 1 71'
sed 's/case compare(n, 4:UInt64)/case (GT:Ordering)/' "$source" > "$main"
check_command '41 3 3 3 42 1 71'
sed -e 's/Ordering {..}, compare/Ordering as Rank, compare as decide/' \
    -e '2,$s/Ordering/Rank/g' -e '2,$s/compare(/decide(/g' "$source" > "$main"
check_command '41 1 2 3 42 1 71'
sed 's/LT -> 1:UInt64;/Before | n == 3:UInt64 -> 51:UInt64; LT -> 1:UInt64;/' "$source" > "$main"
check_command '41 51 2 3 42 1 71'
sed 's/LT -> 1:UInt64;/Before | n == 0:UInt64 -> 51:UInt64; LT -> 1:UInt64;/' "$source" > "$main"
check_command '41 1 2 3 42 1 71'
cp workloads/level-1/enum-case.cod "$main"
check_command '22 11'
check_booters "$suite/Compare.cod" '11 41'

# The alias covers LT. Repeating it or guarding GT cannot supply the missing case.
for edit in '/GT ->/d' 's/GT ->/Before ->/' 's/GT ->/GT | n == 5:UInt64 ->/'; do
    sed "$edit" "$source" > "$main"
    reject "$main" 'value case may finish without a result'
done
for file in Underflow Overflow TooHigh; do reject "$suite/$file.cod" 'outside the backing'; done
for file in Truncated AllOnes; do reject "$suite/$file.cod" 'no such member'; done
reject "$suite/OtherDomain.cod" 'required return type'
reject "$suite/Unsigned.cod" 'required type'

cp "$suite/Decode.cod" "$main"
check_command '1 2 3 71'
sed 's/return case read_code(count, input):Ordering of/val answer <- read_code(count, input):Ordering; return case answer of/' "$suite/Decode.cod" > "$main"
check_command '1 2 3 71'
# A published checked scalar result uses a different tag from a source declaration.
sed -n '/^proc read_code/,/^}/p' "$suite/Decode.cod" | sed '1s/^/export /' > "$tmp/Read.cod"
sed '/^proc read_code/,/^}/cusing "./Read.cod" read_code;' "$suite/Decode.cod" > "$main"
check_command '1 2 3 71'
sed 's/\bInt64/Int8/g; s/checked(255:/checked(4:/' "$suite/Decode.cod" > "$main"
check_command '1 2 3 71'
for width in UInt32 UInt64; do
    sed "s/input:UInt64/input:$width/g; s/) -> UInt64 forall/) -> $width forall/; s/:UInt64));/:$width));/" "$suite/Advance.cod" > "$main"
    check_command '3 41 41 41 71'
    sed -i "s/(input:Step)/((259:$width):Step)/" "$main"
    reject "$main" 'no such member'
done
cat > "$main" <<'END'
using symbol "std:io" @print;
enum Step:UInt8 { A = 3 }
func ok(value:UInt64) -> bool { return (value + 1:UInt64):Step == (A:Step) }
behave @print(if (ok(2:UInt64)) { 41:UInt64 } else { 0:UInt64 });
END
check_command '41'
for kind in Other bool; do
    cat > "$main" <<END
enum Step:UInt8 { A = 3 }
enum Other:UInt8 { A = 3 }
func check(input:$kind) -> Step { return input:Step }
END
    reject "$main" 'incompatible enum type'
done

# An annotation can preserve a selected spelling only in its original domain.
cat > "$main" <<'END'
using "./Order.cod" Ordering { LT };
using symbol "std:io" @print;
func test() -> UInt64 {
    if (((-1:Int64):Ordering) != (LT:Ordering)) return 0:UInt64;
    if (((-1:Int32):Ordering) != (LT:Ordering)) return 1:UInt64;
    return 41:UInt64
}
behave @print(test());
END
check_command '41'
cat > "$main" <<'END'
using "./Order.cod" Ordering { LT };
enum Other:Int8 { No = -1 }
func wrong() -> Other { return LT:Other }
END
reject "$main" 'incompatible enum type'

cp "$suite/Words.cod" "$main"
check_command '40 41 42 43 71 1 72 73 74'
cat "$tmp/Mark.cod" > "$main"
sed '/^using ".*Mark.cod"/d' "$suite/Words.cod" >> "$main"
check_command '40 41 42 43 71 1 72 73 74'
for edit in 's/code:Mark/(4294967295:Int64):Mark/' 's/code:Word/(-1:Int64):Word/' \
    's/code:Ordering/(18446744073709551615:UInt64):Ordering/'; do
    sed "$edit" "$suite/Words.cod" > "$main"
    reject "$main" 'no such member'
done
for code in 'Bad = -2147483649' 'Bad = 2147483648' 'Last = 2147483647, Excess'; do
    echo "enum Limit:Int32 { $code }" > "$main"
    reject "$main" 'outside the backing'
done

# Check the generated C separately from the booter's native call profile.
cp "$suite/Provider.cod" "$main"
"$seed" --translate "$main" --emit-llvm "$tmp/provider.ll" --emit-c-provider "$tmp/seed"
for compiler in "${booters[@]}"; do
    "$compiler" --check-declarations "$main"
    "$compiler" --emit-c-provider "$main" "$tmp/provider"
    for ext in h c; do cmp "$tmp"/{seed,provider}/cod_providers."$ext"; done
done
"$clang" -I"$tmp/provider" "$tmp/provider.ll" "$tmp/provider/cod_providers.c" \
    "$suite/roundtrip.c" "$runtime" -o "$tmp/roundtrip"
expect_lines 41 "$tmp/roundtrip"
"$clang" -DCHECK_BOUNDARY -I"$tmp/provider" "$tmp/provider/cod_providers.c" \
    "$suite/roundtrip.c" -o "$tmp/boundary"
"$tmp/boundary"
printf '%d shared commands, selected cmp, %d rejections and provider agreement across %d booter(s)\n' \
    "$positive" "$negative" "${#booters[@]}"
