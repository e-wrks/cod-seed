# Stored values

From the root with a Linux bootstrap, run the following with each installed booter.

```sh
w=workloads/level-2/stored-width
bash "$w/actions.sh" build/checked/bin/cod-booter
bash "$w/reader.sh" ../cod-effects/papers/examples/dependent-rules build/checked/bin/cod-booter
```

[Capture](Capture.cod) invokes an action returned by a factory from inside a
synchronous supplier. Expect 61 then 0. The second receiver must stay idle.
The script also moves the region, calls twice and checks the single cleanup.
[Offset](Offset.cod) reads the second byte from a callable record directly.
Expect 61 then 41. Vary the field width and the next record independently.

The [manifest edit](manifest.diff) applies after the five-rule copy edit in
[the declarative trial](../../level-3/declarative). Use the same dependent-rules
reference from cod-effects 3194180. Compare all 15 probes, 21 declarations
and eight trivia cases. The action comes straight from the factory and uses
the original byte settings. This control rebuilds it for each declaration,
so it needs a writable input and allocation in the grammar owner. The earlier
retained plan and its measurements remain a separate comparison.
