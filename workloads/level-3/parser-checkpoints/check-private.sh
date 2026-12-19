#!/usr/bin/env bash
# Reuse the unmodified private booter, with the checkpoint change only in a copy.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
driver=$(realpath "${1:?pass the prepared and built private-profile directory}")
tmp=$(mktemp -d "$driver/checkpoints.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
ln -s "$driver/preserve" "$tmp/"
mkdir -p "$tmp/build"/{bin,lib}
ln "$driver/build/bin/cod-booter" "$tmp/build/bin/"
ln -s "$driver/build/bin/clang" "$tmp/build/bin/"
ln -s "$driver/build/lib/"*.a "$tmp/build/lib/"
ln -s "$tmp/booter/library" "$tmp/build/lib/cod"
cp -a "$driver/booter" "$tmp/"
cp -a booter/library/pcl "$tmp/original"
patch -s --fuzz=0 -p1 -d "$tmp/original" < "$here/pcl.diff"
for file in Session.cod Choice.cod Run.cod; do
    target=$tmp/booter/library/pcl/$file
    sed 's/where \[/∀[/g' "booter/library/pcl/$file" | cmp - "$target"
    sed 's/where \[/∀[/g' "$tmp/original/$file" > "$target"
done
bash "$here/../private-profile/check.sh" "$tmp"
bash "$here/../parser-authoring/verify.sh" "$tmp"
sha256sum --quiet -c "$driver/preserve"
