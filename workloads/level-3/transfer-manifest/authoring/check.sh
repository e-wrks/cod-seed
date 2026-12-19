#!/usr/bin/env bash
# Apply the edits outside the checkout. The original three-branch driver
# continues to test its own vocabulary and expected sets.
set -euo pipefail
controls=
if (( $# )); then controls=$(realpath "$1"); fi
here=$(dirname "$(realpath "$0")")
cd "$here/../../../.."
repo=$PWD
stage=$(mktemp -d "${TMPDIR:-/tmp}/manifest-edits.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
export TMPDIR=$stage
ulimit -s 65536
mkdir -p "$stage/workloads/level-3" "$stage/bin" "$stage/lib"
ln -s "$repo/booter" "$stage/booter"
bash "$here/../../parser-backtracking/stage.sh" "$stage" "${3:-build/checked/bin/cod-booter}"
git archive 119ffe1 booter/library | tar -xC "$stage/lib" --strip-components=1
python3 "$here/../../pinned-clauses.py" "$stage/lib/library"
if [[ -n $controls ]]; then bash "$controls/check.sh" "$repo"; fi
link_driver() {
    "$stage/bin/cod-booter" --check-declarations "$src/$1.cod"
    "$stage/bin/cod-booter" "$src/$1.cod" "$stage/edits.o"
    "$stage/bin/clang" -O1 -Wl,--gc-sections -ffunction-sections -fdata-sections \
        -Ibooter/shared -Ibooter/shared/include -Ibuild/first \
        "$stage/edits.o" build/first/cod_providers.c booter/native/{path,source,source_use}_provider.c \
        build/lib/libcod-runtime.a -o "$stage/edits"
}

modes=(candidate dependent entry)
if [[ -n $controls && -f $controls/factored.diff ]]; then modes+=(factored); fi
modes+=(reject explicit dynamic baseline)
if [[ ${2:-} == --shared ]]; then
    adapters=$here/../../reader-adapters
    modes=(candidate dynamic shared methods whole)
fi
for mode in "${modes[@]}"; do
    src=$stage/workloads/level-3/$mode
    mkdir "$src"
    git archive 16e6c8e workloads/level-3/transfer-manifest | tar -xC "$src" --strip-components=3
    python3 "$here/../../pinned-clauses.py" "$src"
    cp "$here"/{Edits.cod,changes.manifest} "$src/"
    patch -s -d "$src" -p1 --fuzz=0 < "$here/limits.diff"
    prefix=
    if [[ $mode == baseline ]]; then
        mv "$stage/lib/cod" "$stage/lib/private"
        ln -s "$stage/lib/library" "$stage/lib/cod"
        git show 7da160a:workloads/level-3/transfer-manifest/authoring/Edits.cod > "$src/Edits.cod"
        sed -i 's/^    parse_inline_head(source, run, issue, result);/    attempt(() => {{ parse_inline_head(source, run, issue, result) }}, run);/' "$src/InlineFrame.cod"
        prefix=baseline-
        patch -s -d "$src" -p1 --fuzz=0 < "$here/baseline-limits.diff"
    fi
    if [[ $mode == dependent ]]; then
        cp "$here/.."/{InlineFrame,ManifestTokens}.cod "$src/"
    fi
    if [[ $mode == entry ]]; then
        cp "$here/../ManifestTokens.cod" "$here/entry"/{Number,InlineFrame,CheckEntry}.cod "$src/"
        # Expose the same limits grammar to the Haskell policy observer.
        mkdir "$stage/policy"
        sed 's/^module Main (main) where$/module Reference where/' "$src/Reference.hs" > "$stage/policy/Reference.hs"
        ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -i"$stage/policy" -outputdir "$stage/policy" \
            "$here/entry/Entry.hs" -o "$stage/policy/check"
        "$stage/policy/check" > "$stage/policy/cursors"
        # Both reject at byte 1 on 4x. Exhausted choice restores byte 0.
        test "$(sed -n '9p' "$stage/policy/cursors")" = 1
        sed -i '9s/^1$/0/' "$stage/policy/cursors"
        # CoD also repeats the alternative inside a live number callback.
        echo 1 >> "$stage/policy/cursors"
        "$stage/bin/cod-booter" --check-declarations "$src/CheckEntry.cod"
        "$stage/bin/cod-booter" --run "$src/CheckEntry.cod" > "$stage/policy/actual"
        diff -u "$stage/policy/cursors" "$stage/policy/actual"
        echo "entry checked 10 policy cursors and the nested retry"
    fi
    if [[ $mode == factored ]]; then
        cp "$here/../ManifestTokens.cod" "$here/entry/InlineFrame.cod" "$src/"
        python3 "$here/../../pinned-clauses.py" < "$controls/factored.diff" | sed "s/attempt, continue_with,/continue_with,/" | patch -s --fuzz=0 -d "$src" -p1
    fi
    if [[ $mode == explicit || $mode == dynamic ]]; then
        cp "$here/../ManifestTokens.cod" "$here/reject/Reject.cod" "$here/views/$mode/InlineFrame.cod" "$src/"
    fi
    if [[ $mode == shared || $mode == methods ]]; then
        cp "$here/../ManifestTokens.cod" "$here/reject/Reject.cod" "$here/views/dynamic/InlineFrame.cod" \
            "$adapters/Tokens.cod" "$src/"
        for edit in scope manifest; do
            patch -s -d "$src" -p1 --fuzz=0 < "$adapters/$edit.diff"
        done
        if [[ $mode == methods ]]; then
            patch -s -d "$src" -p1 --fuzz=0 < "$adapters/methods.diff"
        fi
    fi
    if [[ $mode == whole ]]; then
        cp "$here/../ManifestTokens.cod" "$here/reject/Reject.cod" "$here/views/explicit/InlineFrame.cod" \
            "$adapters/whole/Tokens.cod" "$src/"
        patch -s -d "$src" -p1 --fuzz=0 < "$adapters/scope.diff"
        patch -s -d "$src" -p1 --fuzz=0 < "$adapters/whole/manifest.diff"
    fi
    if [[ $mode == reject ]]; then
        cp "$here/../ManifestTokens.cod" "$here/reject"/{Reject,Rules,InlineFrame,Policies,Boundaries}.cod "$src/"
        for test in Policies Boundaries; do
            "$stage/bin/cod-booter" --check-declarations "$src/$test.cod"
            "$stage/bin/cod-booter" --run "$src/$test.cod" > "$stage/$test"
        done
        diff -u "$stage/policy/cursors" "$stage/Policies"
        diff -u <(printf '%s\n' 31 32 31 33 17 41) "$stage/Boundaries"
        echo "reject matched policy cursors, retry, recovery and cleanup"
    fi
    if [[ -n $controls ]]; then
        cp "$here/Observe.cod" "$src/"
        expected_probe=$here/probe.expected
        if [[ $mode == baseline ]]; then
            git show 7da160a:workloads/level-3/transfer-manifest/authoring/Observe.cod > "$src/Observe.cod"
            expected_probe=$controls/probe.expected
        fi
        "$stage/bin/cod-booter" --check-declarations "$src/Observe.cod"
        "$stage/bin/cod-booter" --run "$src/Observe.cod" | python3 "$here/probe.py" > "$stage/probe.out"
        diff -u "$expected_probe" "$stage/probe.out"
        echo "$mode matched 15 choice and payload observations"
    fi
    for edit in limits copy reorder; do
        if [[ $edit != limits ]]; then
            patch -s -d "$src" -p1 --fuzz=0 < "$here/$prefix$edit.diff"
        fi
        if [[ $edit == limits ]]; then
            head -15 "$here/changes.manifest" > "$src/changes.manifest"
            head -15 "$here/changes.expected" > "$stage/expected"
        else
            cp "$here/changes.manifest" "$src/"
            cp "$here/changes.expected" "$stage/expected"
        fi
        if [[ $mode == candidate ]]; then
            ghc -v0 -O0 -Wall -Werror -package megaparsec-9.8.3 -outputdir "$stage/$edit" "$src/Reference.hs" -o "$stage/reference"
            "$stage/reference" "$src/changes.manifest" | python3 "$here/rows.py" hs > "$stage/hs.rows"
            diff -u "$stage/expected" "$stage/hs.rows"
            "$stage/reference" "$here/trivia.manifest" | python3 "$here/rows.py" hs > "$stage/hs.rows"
            diff -u "$here/trivia.expected" "$stage/hs.rows"
        else
            cmp "$stage/$edit.hs" "$src/Reference.hs"
        fi
        cp "$src/Reference.hs" "$stage/$edit.hs"
        link_driver Edits
        (cd "$src" && "$stage/edits") | python3 "$here/rows.py" cod > "$stage/cod.rows"
        if [[ $mode != baseline ]]; then
            sed -i 's/^error | 343 | "frame" | "note" | "route"$/error | 347/' "$stage/expected"
        fi
        diff -u "$stage/expected" "$stage/cod.rows"
        cp "$here/trivia.manifest" "$src/changes.manifest"
        (cd "$src" && "$stage/edits") | python3 "$here/rows.py" cod > "$stage/cod.rows"
        diff -u "$here/trivia.expected" "$stage/cod.rows"
        echo "$mode $edit matched $(wc -l < "$stage/expected") statements and 8 trivia cases"
    done
    if [[ $mode == explicit || $mode == dynamic || $mode == shared || $mode == methods || $mode == whole ]]; then
        # Keep the new rule. Restore the original three alternatives
        # and their independent diagnostics, recovery and span checks.
        cp "$here/.."/{Manifest,IndexedManifest,CheckPayloadPolicies}.cod "$src/"
        link_driver IndexedManifest
        (cd "$src" && "$stage/edits") > "$stage/indexed"
        diff -u <(printf '%s\n' 123201423601 14395455 22 526 25 6 16 17 5473 19 1 37 1919 1 31 15 5213147 13 14 14) "$stage/indexed"
        echo "$mode matched 20 linked manifest results"
    fi
done
