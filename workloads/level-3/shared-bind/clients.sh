#!/bin/bash
# Isolate the method-polymorphic vocabulary from the shipment provider.
set -euo pipefail
h=$(dirname "$(realpath "$0")")
l=$(dirname "$h")
stage=$(realpath "$1")
n=$stage/clients
mkdir -p "$n"/{bin,lib/cod}
ln -s "$stage/build/bin/clang" "$n/bin/"
cp "$stage/build/bin/cod-booter" "$n/bin/"
ln -s "$stage"/build/lib/libcod-*.a "$n/lib/"
cp -a "$stage/booter/library/." "$n/lib/cod/"
migrate() { sed -E 's/where \[/∀[/g;s/ from \(@[^)]*\)//g' "$1" > "$2"; }
old=$l/native-action-bind/native
migrate "$old/Monad.cod" "$n/lib/cod/monad/__modu__.cod"
for name in Twice OneBind Identity; do migrate "$old/$name.cod" "$n/$name.cod"; done
ga=$l/generic-action-architecture
migrate "$ga/native/Ordinary.cod" "$n/Ordinary.cod"
sed 's/Ordinary/Parsing/g' "$n/Ordinary.cod" > "$n/Policy.cod"
cp "$l"/action-syntax-and-pcl/reader/{TraceUse,Checked}.cod "$n"
migrate "$l/transfer-manifest/authoring/reject/Reject.cod" "$n/Reject.cod"
patch -s --fuzz=0 -o "$n/Guarded.cod" "$ga/native/Packets.cod" "$ga/PacketsTwice.diff"
migrate "$n/Guarded.cod" "$n/Packets.cod"
rm "$n/Guarded.cod"
src=$stage/booter/library/pcl
dest=$n/lib/cod/pcl
sed 's/"monad" Alternative;/"monad" { Alternative, Monad };/' "$src/Alternative.cod" > "$dest/Alternative.cod"
cat "$h/Bind.inc" >> "$dest/Alternative.cod"
sed '/^export proc combine/,$d;s/ordered_choice }/ordered_choice, ParseOutcome, continue_with }/' "$src/Boundary.cod" > "$dest/Boundary.cod"
cat "$h/Boundary.inc" >> "$dest/Boundary.cod"
