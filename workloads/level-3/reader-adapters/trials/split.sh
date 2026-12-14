#!/usr/bin/env bash
# Compare a module split on one parser view with independent S and P roles.
# The three located stops are current profile observations. All three
# should eventually give the same cursor as the original View.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../../build/checked/bin/cod-booter}")
scratch=$(mktemp -d "${TMPDIR:-/tmp}/split-view.XXXXXXXX")
trap 'rm -r -- "$scratch"' EXIT
cp "$here/../../transfer-manifest/authoring/entry/trials/View.cod" "$scratch"
cd "$scratch"

sed -e '/^proc exercise/,$d' -e '/@print/d' -e 's/^view Input/export view Input/;s/^func input/export func input/;s/^proc read/export proc read/' View.cod > Tokens.cod
{
  head -2 View.cod
  echo 'using "./Tokens.cod" {Input, input, read};'
  sed -n '/^proc exercise/,$p' View.cod
} > Imported.cod
sed '/^export proc read/,$d' Tokens.cod > Factory.cod
{
  head -2 View.cod
  echo 'using "./Factory.cod" {Input, input};'
  sed -n '/^proc read/,$p' View.cod
} > Local.cod
sed -e 's/Tokens.cod/Factory.cod/;s/Input, input, read/Input, input/;/    read(it);/d' Imported.cod > Unused.cod
sed -e '/    view it :=/a\    expect_chunk(it.session, it.bytes, it.issue, "4"):void;' Unused.cod > Projection.cod

cursor() {
    "$booter" --check-declarations "$1.cod"
    "$booter" --run "$1.cod" > actual
    diff -u <(echo "$2") actual
}
limit() {
    local flag status
    for flag in --check-declarations --run; do
        status=0
        "$booter" "$flag" "$1.cod" > actual 2>&1 || status=$?
        if ((status != 1)) || ! grep -Fq "$2" actual; then
            echo "Recheck $1 ($flag, status $status)" >&2
            cat actual >&2
            exit 1
        fi
    done
}
cursor View 1
cursor Unused 0
limit Imported 'Tokens.cod:14:8:'
limit Local 'Local.cod:4:19:'
limit Projection 'Projection.cod:8:18:'
echo 'Local read and unused imported factory ran. Three split reader limits reproduced.'
