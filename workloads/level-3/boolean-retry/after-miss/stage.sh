#!/bin/bash
# After ../prepare.sh, keep the same compiler and vary the two private library roots.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
work=$(realpath "${1:?prepared comparison}")
cd "$work"
mkdir prev
mkdir -p prev/build/{bin,lib} prev/booter
cp -a test/booter/library prev/booter/
cp test/build/bin/cod-booter prev/build/bin/
ln -s "$work/test/build/bin/clang" prev/build/bin/
ln -s "$work"/test/build/lib/libcod-*.a prev/build/lib/
ln -s "$work/prev/booter/library" prev/build/lib/cod
for stage in base prev test; do
    bash "$here/../../shared-bind/clients.sh" "$stage"
done
for entry in build clients; do
    cmp "prev/$entry/bin/cod-booter" "test/$entry/bin/cod-booter"
    diff -rq "prev/$entry/lib/cod" "test/$entry/lib/cod"
done
patch -s --batch --fuzz=0 -p1 -d test < "$here/entry.patch"
