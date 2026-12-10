#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [[ $(uname -sm) != 'Linux x86_64' ]]; then
    echo 'The bootstrap binary package list currently targets Linux x86_64.' >&2
    exit 1
fi

deps="$PWD/.deps"
lockfile=booter/toolchain/linux-64.explicit
mkdir -p "$deps"
# Coordinate installation across simultaneous builds of this checkout.
(
    flock 9
    if [[ -x "$deps/llvm/bin/clang" && -x "$deps/llvm/bin/llvm-config" ]] &&
        cmp -s "$lockfile" "$deps/installed.explicit"; then
        exit 0
    fi
    if [[ ! -x "$deps/bin/micromamba" ]]; then
        archive=$(mktemp "$deps/micromamba.XXXXXXXX")
        trap 'rm -f "$archive"' EXIT
        url=https://conda.anaconda.org/conda-forge/linux-64/micromamba-2.10.0-0.tar.bz2
        curl --fail --location --silent --show-error --retry 3 "$url" -o "$archive"
        echo "9a97976244929bbae28fb1fae504e74a3e7e6d1932870e3a03321f01b7fbd07b  $archive" | sha256sum --check --status
        tar -xjf "$archive" -C "$deps" bin/micromamba
    fi
    rm -f "$deps/installed.explicit"
    # An explicit package list installs the named binaries without a solve.
    MAMBA_ROOT_PREFIX="$deps/cache" "$deps/bin/micromamba" create \
        --no-rc --yes --prefix "$deps/llvm" --file "$lockfile"
    cp "$lockfile" "$deps/installed.explicit"
) 9>"$deps/install.lock"

exec make "$@"
