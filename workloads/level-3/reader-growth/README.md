# Reaching every row after growth

The [original reader](https://github.com/e-wrks/cod-seed/blob/7da160a5b6419cfb4b3288d5c620f2781052b30f/workloads/level-3/operator-declarations/Reader.cod) prepares a row before entering a synchronous callback. The callback can grow the same owner before the reader appends the row. Twelve lines of `f(a,b,g(x,y),c,z)` followed by `ok()`, each terminated by LF, once announced 13 rows but reached only six starting at byte 126. Checking the exit status missed this.

From a regular bootstrap with local Git history, run on Linux with the pinned SDK.

```sh
./build.sh
workloads/level-3/reader-growth/check.sh build
./build.sh selfcheck
workloads/level-3/reader-growth/check.sh build build/checked/bin/cod-booter
```

The [pre-migration replay](https://github.com/e-wrks/cod-seed/tree/9656f0d/workloads/level-3/reader-growth) checks the byte-exact original. The current replay changes its 25 owner clause introducers to the v0.5.2 spelling. It also checks a variant passing `new_row(file)` directly to `read_row`. The variant takes its callback from [34726db](https://github.com/e-wrks/cod-seed/blob/34726dbf8e810cca4fa4061b77fb146054331e06/workloads/level-3/operator-declarations/Reader.cod) to match the original row initialization. The [current readers](../operator-declarations/missing/) run the same growth checks with explicit completion. Both run with the regular library. They render every tree and diagnostic after scratch closes. An independent expectation checks all positions. Each object runs once normally and once with the [movement observer](../fixity-expressions/observe_move.c). The undeclared `x + y` cases check every diagnostic separately from the declared additions.

The small programs also run through trusted translation. The 32- and 64-bit choices are for the *owner*. Loan checks a fixed binding to a writable target alongside a rebindable slot. Shared enters one supplier twice and rebinds that slot on its first visit. Both retain the original through a forced move. Direct omits the supplier. Wrong owner, escaping local, fixed binding, readonly target, readonly result and overwide input must fail in all three checked commands without a provider.

Packed distinguishes a grouped bits snapshot from a live transfer result. The neighbour stays 11. End places the destination at the end of the initial backing. The destination's layout governs the later read, including the one-byte field. These cover ordinary builtin transfers and retained record references. They do not establish general relocation coverage for every type, action or parser.

Language authority is CoD v0.5.2 [Graph edges and backing movement](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Regions.md#graph-edges-and-backing-movement) and [Payload transfer and place selection](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Storage.md#payload-transfer-and-place-selection).
