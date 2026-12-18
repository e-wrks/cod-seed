#!/bin/bash
# Exercise the private compiler on the five pinned clients first.
set -euo pipefail
ulimit -s 65536
ulimit -c 0
here=$(dirname "$(realpath "$0")")
trial=$(realpath "${1:?built private profile}")
cd "$here/../../.."
level=workloads/level-3
for input in bind-passability/{Concrete,Twice} two-formals/Decide bind-widening/WidthBind bind-loan/PickBind; do
    git show "2396a80dda7eab443b716bc3ab450183f30cfa42:$level/$input.cod" | cmp - "$level/$input.cod"
done
sha256sum --quiet -c "$trial/preserve"
work=$(mktemp -d "$trial/native-bind.XXXXXXXX")
trap 'rm -r -- "$work"' EXIT
export TMPDIR=$work
mkdir "$work"/{bin,lib}
ln "$trial/build/bin/cod-booter" "$work/bin/"
ln -s "$trial/build/bin/clang" "$work/bin/"
ln -s "$trial/build/lib/"*.a "$work/lib/"
cp -a "$trial/booter/library" "$work/lib/cod"
cp "$level"/private-profile/ordinary/*.cod "$work/lib/cod/monad/"
python3 -B "$here/check.py" "$work/bin/cod-booter" "$work"
sha256sum --quiet -c "$trial/preserve"
