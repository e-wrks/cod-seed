#!/bin/bash
set -eu
here=workloads/level-3/generic-action-architecture
q=workloads/level-3/native-action-bind
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
trial=${3:-application}
patch --batch --fuzz=0 -o "$tmp/trial.sh" "$q/grammar.sh" < "$here/$trial.diff"
bash "$tmp/trial.sh" "$1" "$2"
