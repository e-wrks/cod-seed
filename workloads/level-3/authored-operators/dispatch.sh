#!/usr/bin/env bash
# Run on Linux from a built checkout of the dispatch trial.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
repo=$(realpath "$here/../../..")
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR="$stage"
cd "$repo"
ulimit -s 65536
build/checked/bin/cod-booter "$here/CompareDispatch.cod" "$stage/index.o"
.deps/llvm/bin/clang -O1 -Wl,--gc-sections -Wl,--wrap=printf "$stage/index.o" "$here/observe_dispatch.c" \
    -ffunction-sections -fdata-sections -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
    build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c build/lib/libcod-runtime.a -o "$stage/dispatch"
cd "$stage"
cp "$here/shared.operators" .
echo 'vocabulary,check,linear_setup_ns,index_setup_ns,linear_ns,index_ns,index_again_ns,linear_again_ns'
sample() {
    local row
    for trial in {1..5}; do
        row=$(./dispatch)
        [[ ${row%%,*} == "$2" ]]
        echo "$1,$row"
    done
}
sample three 2310
python3 - <<'PY'
from pathlib import Path
p = Path('shared.operators')
extra = ['left 4 decimal !' + '+' * (j + 1) for j in range(29)]
p.write_text('\n'.join(extra + list(reversed(p.read_text().splitlines()))) + '\n')
PY
sample distinct 32531
sed -i 's/decimal !/decimal </' shared.operators
sample overlap 32531
