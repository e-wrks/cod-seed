# Reopening saved report actions

A desk keeps the first, amended and reissued report numbers, a copy and
two batch numbers. The first and copy fields select the same method on
`Issued[ReportId]` with different receiver values. The copy also permits
printing. `Issued[BatchId]` uses the same generic declaration with a
different nominal result. Every field needs a compatible decoder on open.

Use a fresh scratch directory for the project and images. The empty
`.cod/packages` marks the project root. Run from the repository root
with `$stage` set to an existing writable directory.

```sh
b=$PWD/build/checked/bin/cod-booter
project=$(mktemp -d "$stage/desk.XXXXXX")
mkdir -p "$project/.cod/packages"
cp workloads/level-2/saved-report-actions/*.cod "$project/"
(
    cd "$project"
    "$b" --project-git-url https://github.com/e-wrks/cod-seed \
        --project-stable-branch main --run __main__.cod
)
```

Expect `11 3 12 13 14 4 41` twice, one number per line. The writer publishes
and reopens one image at each regional width. Existing image names cannot
be reused for another publication.

To run a separately compiled reader, change the two final `true` arguments
to `false` in the scratch copy, keeping the same project and images. Expect
the same results. Moving the choice of `Issued[ReportId]` to a later field
while retaining all choices must also work. Replacing both
`Issued[ReportId]` initializers with `Amended[ReportId]` leaves the reader
without a required selection. Expect `92` twice before any field runs.
Changing just the stable branch on the original reader also gives `92`
twice. See [CoD v0.4.0, Same-branch direct tags](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Regions.md#same-branch-direct-tags-in-the-booter).

## Stable identity across the receiver change

Run [reopen.py](reopen.py) with a regular booter. It checks both widths,
including an import rename, a missing method selection and a change of
stable branch. To add the historical image, supply a second booter
that still accepts the v0.5.1 forwarding receiver.

```sh
python3 -B workloads/level-2/saved-report-actions/reopen.py build/bin/cod-booter
python3 -B workloads/level-2/saved-report-actions/reopen.py build/checked/bin/cod-booter "$earlier"
```

The [unary decision](Decision.cod) uses the same package, field, module,
name and signature throughout. The old writer returns 41 at both widths.
The regular reader calls the [functor](Fees.cod) through a live Ticket
but must report 92 on both older images. This tests rejection at typed
open. The live selection does not establish support for publishing a
new functor image. See [v0.5.2 Regions § Stable receiver identity](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Regions.md#stable-receiver-identity).
