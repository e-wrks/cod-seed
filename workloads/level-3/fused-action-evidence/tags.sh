#!/bin/bash
set -euo pipefail
tool=$(realpath "${1:?private booter}")
here=$(realpath "$(dirname "$0")")
shared=$(dirname "$tool")/../exp/booter/shared
clang=.deps/llvm/bin/clang
runtime=build/lib/libcod-runtime.a
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
l2=workloads/level-2
expr=workloads/level-3/fixity-expressions
inspect() {
    "$tool" --check-declarations "$1"
    "$tool" --emit-c-provider "$1" "$tmp"
    "$tool" "$1" "$tmp/main.o"
    nm -S "$tmp/main.o" > "$tmp/names"
    if grep -q 'cod_llvm_lexical_target' "$shared/native/llvm/cod_llvm_commands.c"; then
        grep ' cod.lexical.entries$' "$tmp/names"
    else
        ! grep -q ' cod.lexical.entries$' "$tmp/names" || exit 1
    fi
}

inspect "$expr/CheckPredicateArguments.cod"
diff -u <(printf '%s\n' 1 0 0 1) <("$tool" --run "$expr/CheckPredicateArguments.cod")
diff -u <(printf '%s\n' 1 0 0 1) <("$tool" --ptr-bits 32 --run "$expr/CheckPredicateArguments.cod")
diff -u <(printf '%s\n' 1 1) <("$tool" --run "$expr/CheckTermChoice.cod")

# Isolate the outward return from the old void C observers and two-offer intake.
sed -e '1iusing symbol "std:io" @print;' -e '/^proc scan/,/^}/d' -e '/^scan();/d' \
    -e '/^proc "C" inspect/,+1d' -e '/^proc "C" observe/d' -e '/^array LineStarts/d' \
    -e 's/SourceBytes in S,$/SourceBytes in S) -> UInt8,/' -e '/ref starts/d' \
    -e 's/ (bytes, starts)/ (bytes)/' -e 's/^observe_return/behave @print/' \
    "$l2/native-here.cod" > "$tmp/Exit.cod"
inspect "$tmp/Exit.cod"
"$clang" -I"$tmp" "$tmp/main.o" "$tmp/cod_providers.c" "$here/exit.c" "$runtime" -o "$tmp/exit"
test "$("$tmp/exit")" = 41
echo 'Native callback left with 41'

# The regional driver now acquires graph storage. Change just its observation hook.
sed -e 's/cod_lang_region_acquire_growable/cod_lang_graph_region_acquire/g' \
    -e '/uint64_t __real_cod_lang_graph_region_acquire/d' \
    -e '/uint64_t __wrap_cod_lang_graph_region_acquire/iuint64_t __real_cod_lang_graph_region_acquire(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,void **);' \
    -e 's/uint64_t minimum, void \*\*out/uint64_t width, uint64_t extent, uint64_t align, uint64_t workspace, void **out/' \
    -e 's/hint, limit, minimum, out/hint, limit, width, extent, align, workspace, out/' \
    "$l2/native-region-roundtrip-observer.c" > "$tmp/observe.c"
for path in region lexical-array; do
    if [[ -n ${2:-} ]]; then
        "$2" --translate "$l2/native-$path-roundtrip.cod" --emit-llvm "$tmp/probe.ll" --emit-c-provider "$tmp"
        grep -F '@cod.lexical.entries = internal constant [3 x ptr]' "$tmp/probe.ll"
        "$clang" -c "$tmp/probe.ll" -o "$tmp/main.o"
    else
        inspect "$l2/native-$path-roundtrip.cod"
    fi
    "$clang" -I"$tmp" -Ibooter/shared -Ibooter/shared/include -Ibooter/shared/runtime \
        "$tmp/main.o" "$tmp/cod_providers.c" "$tmp/observe.c" "$runtime" \
        -Wl,--wrap=mremap,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_lexical_span_reserve,--wrap=cod_lang_lexical_span_release \
        -o "$tmp/observe"
    if [[ $path == region ]]; then "$tmp/observe"; else "$tmp/observe" lexical; fi
done
bash "$here/placement.sh" "$tool"
python3 -B "$here/saved.py" "$tool"
"$clang" -std=c11 -O1 -I"$shared/native/llvm" -I"$shared" -I"$shared/include" -I.deps/llvm/include \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "$here/collision.c" \
    -L.deps/llvm/lib -Wl,-rpath,"$PWD/.deps/llvm/lib" -lLLVM-23 -o "$tmp/collision"
"$tmp/collision"
"$clang" -std=c11 -O1 -Wall -Wextra -Werror "$here/image.c" -o "$tmp/writer"
"$clang" -std=c11 -O1 -Wall -Wextra -Werror -DREADER "$here/image.c" -o "$tmp/reader"
(cd "$tmp" && ./writer && ./reader)
