#!/bin/bash
# Assemble the private compiler without a worktree or intermediate trials.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
out=$(realpath "${1:?empty private directory}")
cd "$here/../../.."
test -d "$out" && test -z "$(ls -A "$out")" || exit 1
(
    set -o noclobber
    {
        sha256sum build/bin/cod-booter build/bin/cod-seed build/checked/bin/cod-booter \
            build/lib/libcod-llvm.a build/lib/libcod-runtime.a
        find -L build/lib/cod -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum
    } > "$out/preserve"
)
git archive ab42fc5e934a5a11307a87476581e8ef5c9e55c8 seed booter | tar -xC "$out"
git show 9656f0d467ffcec18a5bde8086ba739c455a315e:workloads/level-3/parser-backtracking/pcl.diff |
    patch -s --batch --fuzz=0 -d "$out/booter/library/pcl" -p1
# Only these frozen booter and bundled library inputs use this spelling
# exclusively on declarations. Never apply the substitution to a client.
find "$out/booter" -type f -name '*.cod' -exec sed -i 's/where \[/∀[/g' {} +
patch -s --batch --fuzz=0 --no-backup-if-mismatch -d "$out" -p1 < "$here/compiler.patch"
