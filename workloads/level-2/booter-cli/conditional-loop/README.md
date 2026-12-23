# Loop control and local cleanup

Run from the repository root after building the corresponding drivers.

```sh
python3 workloads/level-2/booter-cli/conditional-loop/control.py \
    build/bin/cod-seed build/bin/cod-booter build/checked/bin/cod-booter
bash workloads/level-2/booter-cli/conditional-loop/check.sh build/bin/cod-booter
```

The [CoD v0.8.2 completion and feedback rules](https://github.com/e-wrks/cod-lang/blob/v0.8.2/spec/Iteration.md#completion-and-feedback)
give an ordinary loop its own bare transfers. In the
[name collision](../../../../design/CallEntry.md#control-targets-in-loop-bodies),
both `0 .. 2` and `(0 .. 2)` give **0 91** for break and **0 1 91**
for continue. Only zero visits take the returning alternative and print
**82**. A finalizer can replace either transfer, giving **0 77**.
The authored cursor prints **40** at each advance. Its initial false
test gives **10 20 82** even if a visit would return.

The [local cleanup examples](../../../../design/Cleanup.md#local-transfers-in-callbacks-and-deferred-blocks)
distinguish the finalizer active at a loop or case from the one active at
registration. A delayed loop between finalizers prints **76 61 78 91**.
Feedback, call break, supplier return and caught failure each have a
separate control. An inner range break preserves generator feedback
**301 302 41**.

The Python check links seed bitcode and both booter outputs independently.
Each booter also runs the hosted caller, checks declarations and emits a
provider. Only the booters check value-bearing case breaks and reject
invalid transfers in all five commands. The trusted seed has no
value-bearing case break in this profile.
