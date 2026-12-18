# Choose after one receipt

A producer selects a writable counter. Cleanup sets it to 49, redirects the receiver to another counter also containing 49, and flips a Boolean. Only then can the helper decide whether to increment the selected counter or preview an increment. Every answer is 50, so we observe both counters and the bit too.

The private compiler runs [the exact concrete helper](Concrete.cod). The [literal proposal](Decide.cod) still stops at the first `∃` at 23:5. A separate static comparison closes that declaration to the exact concrete input, byte for byte. The CoD body makes the decision at runtime.

| Input | Starts false | Starts true |
| --- | --- | --- |
| Live bit, value f and writable k | 50 50 49 1 | 50 49 49 0 |
| Copied bit, early read or a different live bit | 50 49 49 1 | 50 50 49 0 |
| Exchange f and k with the live bit | 50 49 49 1 | 50 50 49 0 |
| Readonly result with two value continuations | 50 49 49 1 | 50 49 49 0 |
| Receive twice, branch on the final bit and use the first target | 50 49 49 0 | 50 50 49 1 |
| Explicitly return the redirected target during cleanup | 50 49 50 1 | 50 49 49 0 |

Each cell gives answer, original counter, next counter and final bit. The [ordinary caller](Decision.cod) uses a direct reread of the redirected field for the last control. The action helper has no access to that field, so the producer must deliver the new selection explicitly.

## Inputs and boundary

The [ordinary control](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7845725567) and [two action inputs](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7846676376) exercise the [v0.5.0 Calls proposal, Passability at an action parameter](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#passability-at-an-action-parameter). The ordinary comparison uses [v0.4.0 Calls, Argument binding and defaults](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#argument-binding-and-defaults). Concrete.cod applies just the issue's replacement of decide. The installed control with an extra semicolon after `ref saved = x()` runs separately.

Both installed stages at 1259b0c stop on the action inputs at 6:44. With historical syntax the concrete control reaches the receiver at 5:6. On the reconstructed [bind-cap compiler](../bind-cap/README.md) the concrete helper stops at 22:5 even without a call. Isolating each formal shows the producer and the writable action stop at their declarations. The value action reaches its argument at 34:19. The same selections work directly as `plus(read())`.

## What is checked

[The compiler patch](compiler.patch) distinguishes a mutable or readonly word result, a value input and a writable input, each under a verified imported empty cap. The mode stays with the corresponding action fact. Ordinary argument checks retain nominal cap identity, the owner equation, presence, access and reservation. The two receiver descriptors passed to f and k retain their selected entries. Changing the value method to add nine produces 58 in the same closed helper. A separate library root containing only two empty caps runs the exact input without Monad and rejects exchanging those cap identities.

The invocation uses the existing locator and image tag, with the owner controller supplied separately. The producer's locator becomes available on successful return through cleanup. The value branch reads the target then. The writable branch passes the checked locator and a nonallocating owner view. There is no new dispatcher or public ABI.

The 114-line [close.py](close.py) is a separate admission and specialization experiment on the pinned header and straight-line named actuals. It uses source names in a single unaliased scope. It takes A from x and the two input contracts separately from f and k. It checks owner agreement and the directional access requirement at **each** argument before emitting any program. It retains the live bit expression and both branches. The native compiler checks every emitted body and the actual presentations. A false value annotation on Increment still fails at 40:5.

* One closure changes five lines inside decide, including the receive binding. The other 42 lines, client calls and provider stay unchanged. The specialized input is identical to Concrete.cod.
* Repeated contracts share a helper. Exchanging the two continuations in a second call emits one further ten-line helper and renames that use. The comparison exercises both orders, repeated value and writable parameters, and two different value methods.
* On a readonly result the static test rejects the writable actual at 41:36 or 41:31 even without a live caller. The concrete version rejects the writable use at 28:25. Wrong action owner, independent flag owner, swapped actuals against fixed formals, and a copied local instead of the saved loan also reject. The negative matrix appends an unrelated bad return. Declarations and providers recover it with incomplete status 8. Hosting can stop at the first error. Failed providers leave the destination empty.

This is a finite comparison with the same one-owner loan and two formal modes. It does not establish native existential support, generic owner solving, arbitrary aliases or other action signatures.

## Costs and observations

| Unmarked linked client | CoD lines | Object .text bytes | Regional reserve calls | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Ordinary with migrated declaration introducers | 34 | 8,191 | 6 | 56 |
| Concrete or identical closed helper | 47 | 10,123 | 10 | 60 |
| Two calls sharing one contract | 48 | 10,779 | 10 | 60 |
| Two calls with opposite contracts | 58 | 11,915 | 10 | 60 |

These counts include both fixtures and the additional Add and Increment receivers. The opposite contracts add one 1,123-byte procedure and 1,136 bytes of object text including alignment. No per-call regional reservation appeared on repetition. The compiler patch touches three private files and adds one byte field to the operand facts. Driver object .text grew from 131,143,535 to 131,280,543 bytes here.

[Separate probes](visits.py) mark preparation 1, producer 10, cleanup 11, Add 20 and Increment 30. The live call gave 1, 10, 11, 30 then 1, 10, 11, 20. Construction alone gave 1 each time. The failure test stops after 11, catches the cleanup failure with marker 91 and preserves pending 41. Neither continuation runs. Growth between preparation and decide produced two observed moves at each regional width, 32 and 64. These moves precede the loan reception.

## Replay

Use the preserved 1259b0c installation, native archives, pinned SDK and repository history. From the repository root on the serial private lane run

```sh
d=workloads/level-3/two-formals
trial=$(mktemp -d /ws/EvtWorks/cod-stages/two-formals.XXXXXXXX)
python3 -B "$d/close.py" "$d/Decide.cod" | cmp - "$d/Concrete.cod"
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots the installed files before building the reconstructed private baseline and patched driver with the same private seed. [Replay](replay.sh) prints the input and log directories. The 504 commands cover 168 inputs in declaration checking, provider generation and hosting, including the previous width, loan, fee, identity and admission cases. Eight separate static rejections and 19 linked probes are counted outside those commands. The final check compares all 50 installed hashes. No installation or public library changes are needed.
