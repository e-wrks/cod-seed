#!/bin/bash
set -euo pipefail
home=$(realpath "$(dirname "$0")")
level=$(realpath "$home/../..")
input=$level/generic-action-architecture/native
q=$level/native-action-bind
prefix=$(realpath -m "$2")
bash "$q/prefix.sh" "$1" "$prefix"
cp "$q/native/Monad.cod" "$prefix/lib/cod/monad/__modu__.cod"
cp "$input"/{Base,Decide}.cod "$q/native/Identity.cod" "$home/Run.cod" "$prefix/"
for side in FirstSide LastSide; do
    field=left
    if [[ $side == LastSide ]]; then field=right; fi
    {
        echo 'import "monad" Alternative;'
        echo 'using "./Base.cod" Family;'
        sed -e 's/Parsing/Family/g' -e "s/self.left()/self.$field()/" "$input/Ends.cod"
    } > "$prefix/$side.cod"
done
cp "$home/Observe.cod" "$prefix/Left.cod"
sed 's/FirstSide/LastSide/g' "$home/Observe.cod" > "$prefix/Right.cod"
