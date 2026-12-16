#!/bin/bash
# Run from the primary checkout after build.sh. Only temporary prefixes are written.
set -euo pipefail
ulimit -s 65536
n=$(realpath "$(dirname "$0")")
tool=$(realpath "${1:?private booter}")
prior=$n/../native-action-bind
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
for name in cases/Move reader/Departure; do
    "$tool" "$n/$name.cod" "$stage/program.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        "$n/../fixity-expressions/observe_move.c" -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first "$stage/program.o" \
        build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/program"
    "$stage/program" > "$stage/output" 2> "$stage/moves"
    test "$(grep -c '^large move$' "$stage/moves")" = 2
    expected=(17 17)
    if [[ $name == reader/Departure ]]; then expected=(17 90 41 31 41 17 90 41 31 41); fi
    diff -u <(printf '%s\n' "${expected[@]}") "$stage/output"
    echo "$name after both moves" $(cat "$stage/output")
done

# Isolate the earlier method-polymorphic Monad trial from the shipment library.
mono=$stage/ordinary
bash "$prior/prefix.sh" "$tool" "$mono"
cp "$prior/native/Monad.cod" "$mono/lib/cod/monad/__modu__.cod"
cp "$prior/native/Twice.cod" "$n/../generic-action-architecture/native/Ordinary.cod" \
    "$n"/reader/{Checked,TraceUse}.cod "$mono/"
for name in Checked TraceUse; do
    expected=(99 10 20 41)
    if [[ $name == TraceUse ]]; then expected=(99 10 20 30 41); fi
    "$mono/bin/cod-booter" --check-declarations "$mono/$name.cod"
    "$mono/bin/cod-booter" --emit-c-provider "$mono/$name.cod" "$stage"
    "$mono/bin/cod-booter" --run "$mono/$name.cod" > "$stage/output"
    diff -u <(printf '%s\n' "${expected[@]}") "$stage/output"
    echo "$name" $(cat "$stage/output")
done

# Reuse graph checks with this checkout's migrated stored-action client.
patch -s --fuzz=0 -o "$stage/tags.sh" "$n/../fused-action-evidence/tags.sh" < "$n/tags.diff"
bash "$stage/tags.sh" "$tool" "$n"
