#!/usr/bin/env bash
# Run in the primary checkout after selfcheck.
set -euo pipefail
here=workloads/level-3/composition
base=workloads/level-3/declarative
cb=workloads/level-2/callback-transfers
tm=workloads/level-3/transfer-manifest
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
tool=$(realpath "${1:-build/checked/bin/cod-booter}")
clang=.deps/llvm/bin/clang
runtime=$(dirname "$tool")/../lib/libcod-runtime.a
ulimit -s 65536

check() {
    local file=$1
    shift
    "$tool" --check-declarations "$file"
    "$tool" --run "$file" > "$tmp/actual"
    diff -u <(printf '%s\n' "$@") "$tmp/actual"
}

lost() {
    local mode status
    for mode in --check-declarations --run; do
        status=0
        "$tool" "$mode" "$here/trials/$1.cod" > "$tmp/log" 2>&1 || status=$?
        if [[ $status != 1 && $status != 2 ]] || ! grep -Fq "$2" "$tmp/log"; then
            cat "$tmp/log" >&2
            exit 1
        fi
    done
}
lost Loan 'here symbol signature'
lost LoanLocal 'here symbol signature'
lost Array 'ordinary construction'
lost Leaf 'code 2)'
lost There 'code 5)'
lost Proc 'type-qualified method'

# Compare the public selection separately from access to the saved branch.
sed "/    check (p <|> q <|> r)/i\\    check (try (char 'a' *> char '!') <|> char '?')" "$base/Grouping.hs" > "$tmp/Grouping.hs"
ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$tmp/ghc" "$tmp/Grouping.hs" -o "$tmp/group"
diff -u <(printf '%s\n' '(0,0,"?")' '(1,1,"r")' '(1,1,"r")' '(1,2,"!")') <("$tmp/group")

check "$base/Booleans.cod" 0 1 1
check "$base/Branches.cod" 3 2 3 1 2
check "$here/State.cod" 1 1 41
expected=(2 1 3 5 1 1 2 2 0 0 99 99 2 1 2 6 0 1 99 99)
check "$cb/Mapping.cod" "${expected[@]}"
check "$here/Ticket.cod" "${expected[@]}" 1 1 41
cp "$tm/authoring/reject/Reject.cod" "$tm/ManifestTokens.cod" "$tmp/"
cp "$base/Map.cod" "$tmp/Map.cod"
sed '1i func "C" entered(size:UInt64) -> void;
s/return size/entered(size); return size/' "$base/Map.cod" > "$tmp/Observed.cod"
printf '%s\n' 'mapped 2' 2 1 3 5 'mapped 0' 1 1 2 2 0 0 99 99 'mapped 4' 2 1 2 6 0 1 99 99 > "$tmp/expected"
for form in State Ticket; do
    input=$cb/Mapping.cod
    if [[ $form == Ticket ]]; then input=$here/Ticket.cod; fi
    # Use the same native mapper observer on both real compositions.
    sed -E 's|"\./[^"]+/([A-Za-z]+.cod)"|"./\1"|; s/Map.cod/Observed.cod/; /^view Context/,$d' "$input" > "$tmp/Mapping.cod"
    "$tool" --check-declarations "$tmp/Mapping.cod"
    "$tool" --emit-c-provider "$tmp/Mapping.cod" "$tmp"
    "$tool" "$tmp/Mapping.cod" "$tmp/map.o"
    "$clang" -I"$tmp" "$tmp/map.o" "$cb/mark.c" "$tmp/cod_providers.c" "$runtime" -o "$tmp/map"
    "$tmp/map" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"

    # Insert the same nested invocation in each body, after the delimiter.
    sed -E '1i using "std:exceptions" AssertionFailedError
        /^using "std:exceptions"/d
        /^view Context/,$d
        /^trial/d
        s|"\./[^"]+/([A-Za-z]+.cod)"|"./\1"|
        /^    colon\(\);/r workloads/level-3/composition/trials/nested.inc
    ' "$input" > "$tmp/Nested.cod"
    echo 'trial("0:", 3);' >> "$tmp/Nested.cod"
    # Reentry calls the tracing driver from the body. Only this probe
    # needs the output permission in its cap.
    if "$tool" --check-declarations "$tmp/Nested.cod" >"$tmp/log" 2>&1; then exit 1; fi
    grep -Fq 'std:io::@print' "$tmp/log"
    sed -i '/^cap Counting/s/using @ctx/using @print, using @ctx/' "$tmp/Nested.cod"
    check "$tmp/Nested.cod" 0 1 99 99 1 1 2 2

    # Hold the retention and reentry inputs fixed. Exclude the five mapper runs.
    sed '/^trial("/d' "$here/$form.cod" | sed -E 's|"\./[^"]+/([A-Za-z]+.cod)"|"./\1"|' > "$tmp/Probe.cod"
    "$tool" "$tmp/Probe.cod" "$tmp/probe.o"
    "$clang" -O1 -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve \
        "$base/observe_storage.c" -Ibooter/shared -Ibooter/shared/include "$tmp/probe.o" "$runtime" -o "$tmp/probe"
    "$tmp/probe" > "$tmp/actual" 2> "$tmp/space"
    diff -u <(printf '%s\n' 1 1 41) "$tmp/actual"
    echo "$form releases in order, inner 32 then outer 64"
    cat "$tmp/space"
done
