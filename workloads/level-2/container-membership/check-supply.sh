#!/usr/bin/env bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
booter=$(realpath "${1:-$here/../../../build/checked/bin/cod-booter}")
stage=$(mktemp -d "${TMPDIR:-/tmp}/visit-supply.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cp "$here"/{CheckVisible,Walk,VisiblePrice}.cod "$stage/"
cd "$stage"
sed '/effect @stocked <- 1/a\    report_prices(stock) (key, value) => {};' CheckVisible.cod > Empty.cod
sed -e "s/=> {{/=> {/;s/:void }}/:void }/;s/^    }};$/    };/" -e "/^    {{$/,/^    };$/s/^    };$/    }};/" CheckVisible.cod > Single.cod
# The middle scope owns its installation. The visitor might not run.
sed '/if (count != 1:UInt64 || total/d
     /effect @stocked <- 1/i\    {{
     /effect @stocked <- 0/a\        report_prices(stock) (key, value) => { effect @stocked <- 1:UInt64 };
     /if (count != 1:UInt64) return 2/i\    }};' CheckVisible.cod > After.cod
for driver in CheckVisible Empty Single; do
    "$booter" --check-declarations "$driver.cod"
    "$booter" --run "$driver.cod" > result
    diff -u <(printf '41\n%.0s' {1..4}) result
done
for mode in --check-declarations --run; do
    status=0
    "$booter" "$mode" After.cod > result 2>&1 || status=$?
    if ((status != 1 && status != 2)) || ! grep -q 'supply is unproved' result; then
        cat result >&2
        exit 1
    fi
done
