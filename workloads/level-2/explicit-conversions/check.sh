#!/usr/bin/env bash
# Run from the repository root after ./build.sh selfcheck.
set -euo pipefail
suite=workloads/level-2/explicit-conversions
tmp=$(mktemp -d "${TMPDIR:-/tmp}/cod-conversions.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
seed=build/bin/cod-seed
if (( $# == 0 )); then set -- build/bin/cod-booter build/checked/bin/cod-booter; fi
booters=("$@")
accepted=0
rejected=0

check_output() {
    if [[ ${3//$'\n'/ } != "$2" ]]; then
        printf '%s expected %s, got %s\n' "$1" "$2" "$3" >&2
        exit 1
    fi
}

check_program() {
    local file=$1 expected=$2 compiler output
    "$seed" --translate "$file" --emit-llvm "$tmp/test.ll"
    .deps/llvm/bin/clang "$tmp/test.ll" build/lib/libcod-runtime.a -o "$tmp/test"
    output=$("$tmp/test")
    check_output "$seed $file" "$expected" "$output"
    for compiler in "${booters[@]}"; do
        "$compiler" --check-declarations "$file"
        output=$("$compiler" --run "$file")
        check_output "$compiler $file" "$expected" "$output"
    done
    accepted=$((accepted + 1))
}

reject_program() {
    local file=$1 diagnostic=$2 compiler mode output status
    for compiler in "${booters[@]}"; do
        for mode in --check-declarations --run; do
            status=0
            output=$("$compiler" "$mode" "$file" 2>&1) || status=$?
            # A rejected return can also leave the checker with incomplete coverage.
            if [[ $status == 1 || $status == 2 ||
                ($mode == --check-declarations && $status == 8 && $diagnostic == 'required return type') ]] &&
                [[ $output == *"$file:"*"error:"*"$diagnostic"* ]]; then
                continue
            else
                printf '%s %s %s returned %d\n%s\n' "$compiler" "$mode" "$file" "$status" "$output" >&2
                exit 1
            fi
        done
    done
    rejected=$((rejected + 1))
}

for name in codes exact finite range read rounding mixed stores; do
    case $name in
        codes) expected='10 41 3 42' ;;
        exact) expected='11 12 255 11 13 12 41 11 13 12 41 11 13 12 41' ;;
        finite) expected='17 41 41 41 18446744073709549568 42 0 42 41 41' ;;
        range) expected='9223372036854775807 41 42 0 255 43 43 4294967295 44 44' ;;
        read|mixed|stores) expected=41 ;;
        rounding) expected='4611686568183201792 4611686018427387904' ;;
    esac
    check_program "$suite/$name/__main__.cod" "$expected"
done

# Every input to the explicit conversion is a typed formal. Keep implicit
# argument passing, return, initialization and reassignment independent.
types=(UInt8 UInt32 UInt64 Int64 Float32 Float64)
for source in "${types[@]}"; do
    for target in "${types[@]}"; do
        x=7 y=7
        if [[ $source == Float* ]]; then x=7.0; fi
        if [[ $target == Float* ]]; then y=7.0; fi
        for site in explicit result argument initialize assign; do
            dir=$tmp/$source-$target-$site
            mkdir "$dir"
            file=$dir/__main__.cod
            formal=$source
            value=v
            if [[ $site == explicit ]]; then value=v:$target; fi
            if [[ $site == argument ]]; then formal=$target; fi
            body="return $value"
            if [[ $site == initialize ]]; then body="val t:$target <- v; return t"; fi
            if [[ $site == assign ]]; then
                initial=1
                if [[ $target == Float* ]]; then initial=1.0; fi
                body="val t <- $initial:$target; (t <- v):void; return t"
            fi
            cat > "$file" <<END
using symbol "std:io" @print;
func read(v:$formal) -> $target { $body }
behave @print(if (read($x:$source) == ($y:$target)) { 41:UInt64 } else { 0:UInt64 });
END
            if [[ $site == explicit || $source == "$target" ]]; then
                check_program "$file" 41
                continue
            fi
            case $source-$target in
                UInt8-*|UInt32-UInt64|UInt32-Int64|UInt32-Float64|Float32-Float64)
                    check_program "$file" 41 ;;
                *)
                    if [[ $site == result ]]; then
                        reject_program "$file" 'required return type'
                    else
                        reject_program "$file" 'required type'
                    fi ;;
            esac
        done
    done
done

file=$tmp/__main__.cod
# A copied value may widen. An alias must still refer to the actual type.
cat > "$file" <<'END'
func overwrite(ref p:Float64 in O) -> void forall[const owner O] { (p <- 7.0:Float64):void }
val source <- 1:UInt32;
overwrite(source);
END
reject_program "$file" 'required type'
cat > "$file" <<'END'
func read(v:UInt8) -> UInt64 {
    val a <- v;
    ref b:UInt64 = a;
    return b
}
END
reject_program "$file" 'operand checking failed (code 1)'

# Neither the default nor an earlier exact selection settles a bare tie.
cat > "$file" <<'END'
using symbol "std:io" @print;
default UInt64;
func pick(input:UInt8) -> UInt64 { return 8:UInt64 }
func pick(input:UInt64) -> UInt64 { return 64:UInt64 }
behave @print(pick(7:UInt8));
behave @print(pick(256));
END
check_program "$file" '8 64'
echo 'behave @print(pick(7));' >> "$file"
reject_program "$file" 'ambiguous ordinary method'

codes=$suite/codes/__main__.cod
sed 's/return input:UInt8/return input/;s/return input:Int64/return input/' "$codes" > "$file"
check_program "$file" '10 41 3 42'
for change in backing domain; do
    if [[ $change == backing ]]; then
        sed '/^func code(/s/UInt8/UInt32/g' "$codes" > "$file"
        diagnostic='type assertion'
    else
        sed 's/return input:UInt8/return (input:Priority):UInt8/' "$codes" > "$file"
        diagnostic='enum type'
    fi
    status=0
    output=$("$seed" --translate "$file" --emit-llvm "$tmp/test.ll" 2>&1) || status=$?
    if [[ $status != 2 || $output != *"$file:"* || $output != *"enum"* && $output != *"scalar conversion"* ]]; then
        printf 'Unexpected seed result for %s\n%s\n' "$change" "$output" >&2
        exit 1
    fi
    reject_program "$file" "$diagnostic"
done
sed 's/value:Priority/259:Priority/' "$codes" > "$file"
reject_program "$file" 'no such member'
sed 's/return input:UInt8/return input + 0:UInt8/' "$codes" > "$file"
reject_program "$file" 'required type'

cat > "$file" <<'END'
using symbol "std:io" @print;
func read() -> Float32 { return 16777217:Float32 }
behave @print(read():UInt64);
END
reject_program "$file" 'integer literal'
sed -i 's/16777217:Float32/(16777217:UInt64):Float32/' "$file"
check_program "$file" 16777216

cat > "$file" <<'END'
func write(ref n:Float64 in O) -> void forall[const owner O] { (n <- 7.0:Float64):void }
val value <- 5:UInt32;
write(value);
END
reject_program "$file" 'required type'

cat > "$file" <<'END'
using symbol "std:io" @print;
func read(v:Float64) -> UInt64 { return 1:UInt64 }
func read(v:Float32) -> UInt64 { return 2:UInt64 }
behave @print(read(7:UInt8));
behave @print(read(7:UInt32));
behave @print(read(7.0:Float32));
END
check_program "$file" '2 1 2'
sed -i '/^func read(v:Float32)/a func read(v:UInt8) -> UInt64 { return 3:UInt64 }' "$file"
check_program "$file" '3 1 2'
sed -i '/^func read(v:UInt8)/d; /^func read(v:Float32)/s/Float32/Int64/; /read(7:UInt8)/q' "$file"
reject_program "$file" 'ambiguous ordinary method'

cat > "$file" <<'END'
using symbol "std:io" @print;
behave @print(41:UInt64);
default (64 -> ptr_bits)
default (false -> no_bounds_checks)
default (67108864 -> graph_capacity)
default (4096 -> string_table_cap)
default (3 -> max_diagnostics)
END
check_program "$file" 41
echo 'default (33 -> max_diagnostics)' >> "$file"
reject_program "$file" 'duplicate compiler option'
sed -i '$s/max_diagnostics/unknown_option/' "$file"
reject_program "$file" 'unknown compiler option'
printf 'Seed linked and ran %d programs. Per booter in both modes, %d accepted and %d rejected.\n' \
    "$accepted" "$accepted" "$rejected"
