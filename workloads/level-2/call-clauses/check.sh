#!/usr/bin/env bash
# Run with one installed booter. Keep all negative edits in the scratch copy.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
seed=$(realpath "${2:-build/bin/cod-seed}")
booter=$(realpath "${1:-build/checked/bin/cod-booter}")
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
cp "$here"/*.cod workloads/level-2/container-membership/{CheckVisits,Walk}.cod "$stage/"
cd "$stage"

expect() {
    local file=$1
    shift
    "$booter" --check-declarations "$file.cod"
    "$booter" --run "$file.cod" > out
    diff -u <(printf '%s\n' "$@") out
    echo "$file matched $*"
}

reject() {
    local command status
    for command in --check-declarations --run; do
        status=0
        "$booter" "$command" "$1.cod" >out 2>&1 || status=$?
        if [[ $status != 1 && $status != 2 ]] || ! grep -Fq "$1.cod:" out || ! grep -Fq "$2" out; then
            echo "Unexpected result for $command $1 ($status)" >&2
            cat out >&2
            exit 1
        fi
    done
}

bad_syntax() {
    if "$seed" --parse "$1.cod" >out 2>&1 || ! grep -Fq "$1.cod:" out; then
        cat out >&2
        exit 1
    fi
    case "$1" in
        Old|Single) reject "$1" 'generic declarations use' ;;
        Empty) reject "$1" 'expected a nonempty bracketed list' ;;
        *) reject "$1" 'source read failed' ;;
    esac
}

echo 'Declaration and invocation syntax'
"$seed" --parse HashOf.cod
"$seed" --parse Indexed.cod
# The first unresolved name is the explicit argument on the indexed result.
reject Indexed '2:37:'
sed 's/forall\[K <: Key, const owner O\]/where {K <: Key, const owner O}/' HashOf.cod > Old.cod
sed 's/forall\[K <: Key, const owner O\]/where K/' HashOf.cod > Single.cod
sed 's/forall\[K <: Key, const owner O\]/forall[]/' HashOf.cod > Empty.cod
sed 's/where \[String -> K\]/where {String -> K}/' Digest.cod > OldCall.cod
sed 's/where \[String -> K\]/where [String] where [String]/' Digest.cod > Repeated.cod
sed 's/String -> K/-> K/' Digest.cod > Missing.cod
for test in Old Single Empty OldCall Repeated Missing; do bad_syntax "$test"; done

echo 'Aliases, selection, inference and trailing supplier'
expect Digest 1694847
sed 's/ where \[String -> K\]//' Digest.cod > Inferred.cod
expect Inferred 1694847
sed 's/String -> K/UInt64 -> K/' Digest.cod > WrongType.cod
reject WrongType 'code 2)'
sed 's/String -> K/String -> Unknown/' Digest.cod > WrongLabel.cod
reject WrongLabel 'code 9)'
expect Prices 41 71
sed 's/price(n,7)/price(n,7:UInt8)/g' Prices.cod > Typed.cod
sed '2{h;d};3G' Typed.cod > Reverse.cod
expect Typed 41 71
expect Reverse 41 71
sed '/here -> B/d;s/here -> A/here/' Prices.cod > Tie.cod
reject Tie 'ambiguous ordinary method'
sed 's/price(n,7)/price(n,7:UInt8)/g' Tie.cod > Exact.cod
expect Exact 41
sed 's/walk_prices(bins) (/walk_prices(bins) where [r -> O] (/' CheckVisits.cod > Visit.cod
expect Visit 41 41
sed 's/r -> O/here -> O/' Visit.cod > WrongOwner.cod
reject WrongOwner 'code 5)'

echo 'Static choice including a different inner order after success'
expect Choice 1 1 41
sed '/^val rules/,$d' Choice.cod > Shadow.cod
printf '%s\n' 'val Note <- 71:UInt64;' 'behave @print(Note);' >> Shadow.cod
expect Shadow 71
sed 's/choose(Note, Frame)/Choice[Note, Frame]/' Choice.cod > Written.cod
expect Written 1 41
sed 's/val rules <- choose(choose(Note, Frame), Route);/val inner <- choose(Note, Frame); val rules <- choose(inner, Route);/' Choice.cod > Bound.cod
expect Bound 1 1 41
sed '$a behave @print(parse(choose(choose(Frame, Note), Route)));' Choice.cod > Swapped.cod
reject Swapped 'code 2)'
sed 's/return Choice\[L, R\]/return Choice[R, L]/' Choice.cod > WrongBody.cod
reject WrongBody 'code 10)'
sed '/^    return Choice/i\    val zero <- 0:UInt64; behave @print(1:UInt64 / zero);' Choice.cod > Depart.cod
"$booter" --check-declarations Depart.cod
status=0
"$booter" --run Depart.cod >out 2>err || status=$?
[[ $status == 70 ]] && grep -Fq 'division by zero' err || { cat err >&2; exit 1; }
diff -u <(echo 1) out

echo 'Cooperative starts and lexical placement'
expect Quote 130 230 260 100 130
sed '/^behave @print/,$d' Quote.cod > Other.cod
for type in HolidayParcel Handling BaseRate PeakWithHandling HolidayParcel; do
    echo "behave @print(quote() where [$type]);" >> Other.cod
done
expect Other 230 130 100 260 230
sed 's/ where \[Handling -> T\]//' Quote.cod > Unknown.cod
reject Unknown 'generic type instantiation'
sed '/^func quote/i type Unrelated;' Quote.cod | sed 's/\[Handling -> T/[Unrelated -> T/' > Unrelated.cod
reject Unrelated 'nominal parent'
expect Card 230 130 230 260 100 130
sed 's/here -> there/BaseRate, here/' Card.cod > Positional.cod
sed 's/here -> there/here -> there, BaseRate -> T/' Card.cod > Named.cod
expect Positional 230 130 230 260 100 130
expect Named 230 130 230 260 100 130
sed 's/here -> there/here -> there, BaseRate/' Card.cod > Late.cod
reject Late 'code 2)'
sed 's/here -> there/here -> there, here -> there/' Card.cod > Twice.cod
reject Twice 'code 9)'
sed 's/here -> there/HolidayParcel, here/' Card.cod > Disagree.cod
reject Disagree 'generic type instantiation'
sed 's/return card(HolidayParcel)/effect return card(HolidayParcel)/' Card.cod > Forward.cod
expect Forward 230 130 230 260 100 130

expect Pair 100 230 71 7 301
sed 's/build(71))/build(71)) where [here -> there]/' Pair.cod > Different.cod
reject Different 'code 5)'
expect Placement 100 230 7 230
sed 's/return build(230)/return build(230) where [here -> there]/' Placement.cod > Escape.cod
reject Escape 'code 5)'
sed 's/once() () => { return build(230) }/once() () => {{ const ref local = build(230); behave @print(local.cents) }}/' Placement.cod > Fresh.cod
expect Fresh 100 230 230 71 7 71
sed '/^proc relay/i region Stock { n:UInt64 }
     /const ref sample/i\    own region stock:Stock <- make region { n <- 1:UInt64 };
     s/here -> there/stock -> there/' Placement.cod > Regional.cod
reject Regional 'code 5)'
sed '/^proc relay/i func wrong() -> UInt64 forall[owner there] { const ref other = make PriceCard in there { cents <- 3 }; return other.cents }' Placement.cod > Authority.cod
reject Authority 'allocation through an owner'
sed '/^    once()/c\    effect return build(230)
     /^    return build(71)/d' Placement.cod > Tail.cod
expect Tail 100 7 230 230
sed 's/effect return build(230)/effect return build(230) where [here -> there]/' Tail.cod > LocalTail.cod
reject LocalTail 'cannot prove this call'
sed 's/behave @print(7:UInt64)/return build(71)/' Tail.cod > Replace.cod
expect Replace 100 71 71
sed 's/defer { behave @print(7:UInt64) }/defer build(7)/;s/effect return/return/' Tail.cod > Deferred.cod
expect Deferred 100 230 7 230

# A writable argument can establish authority, but its actual placement
# must still agree with the implicit lexical owner.
expect Input 71
sed '/const ref p =/c\    own region s:Store <- make region { sample = make Price { cents <- 12 } };
     s/return current(p)/return current(s.sample)/' Input.cod > WrongInput.cod
reject WrongInput 'code 6)'
sed 's/there/O/g' WrongInput.cod > RegionalInput.cod
expect RegionalInput 12
sed 's/Note, Frame/UInt64, Frame/g' Choice.cod > Numbers.cod
expect Numbers 1 1 41
sed 's/choose(UInt64, Frame)/choose(Int64, Frame)/' Numbers.cod > Signed.cod
reject Signed 'code 2)'
