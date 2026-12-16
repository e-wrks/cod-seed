#!/bin/bash
# Compare the same three leaves in the same owner. Only the return calculation changes.
set -euo pipefail
ulimit -s 65536
q=workloads/level-3/native-action-bind
a=workloads/level-3/generic-action-architecture
s=$(mktemp -d)
trap 'rm -r -- "$s"' EXIT
bash "$q/prefix.sh" "$1" "$s/prefix"
cp "$q/native/Monad.cod" "$s/prefix/lib/cod/monad/__modu__.cod"
cp "$q/native/"{Twice,OneBind,Identity}.cod "$a/native/Ordinary.cod" "$s/"
tool=$s/prefix/bin/cod-booter
for mode in baseline once nested link twice again;do
    case $mode in
        baseline) calculation='x';;
        once) calculation='keep(x)';;
        nested) calculation='keep(keep(x))';;
        link) calculation='link(x,to_number)';;
        twice) calculation='twice(x,to_number,to_bit)';;
        again) calculation='keep(twice(x,to_number,to_bit))';;
    esac
    {
       echo 'using "./Identity.cod" keep'
       echo 'using "./OneBind.cod" link'
       sed "s/twice(x,to_number,to_bit)/$calculation/" "$q/native/Run.cod"
    } > "$s/profile.cod"
    if [[ $mode == baseline ]];then sed -i '/action result = x;/d;s/result()/x()/' "$s/profile.cod";fi
    if [[ $mode == link ]];then sed -i 's/if (result())/if (result() != 0:UInt64)/' "$s/profile.cod";fi
    "$tool" "$s/profile.cod" "$s/client.o"
    .deps/llvm/bin/clang -O1 -Wl,--wrap=cod_lang_graph_region_acquire,--wrap=cod_lang_region_release,--wrap=cod_lang_region_reserve \
        workloads/level-3/declarative/observe_storage.c -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$s/client.o" build/lib/libcod-runtime.a -o "$s/observe"
    test "$("$s/observe" 2>"$s/usage")" = 41
    echo "$mode $(cat "$s/usage") $(stat -c %s "$s/client.o")"
done
