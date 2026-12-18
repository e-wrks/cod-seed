# What must the customer supply for two charges?

The private booter checks and runs [Order.cod](Order.cod) unchanged. One generic `order` calls one generic `charge` twice. The first full scope supplies two units. The second supplies three boxes. Reversing the two actions changes what the customer owes even though the order still uses the same two caps.

These are the two complete [#77 inputs and acceptance](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7836326156). The trial follows [draft #72 at f804509](https://github.com/e-wrks/cod-lang/blob/f804509de80e8bfca838dd45327d621e674508ce/design/ActionReceiverConstraints.md#what-must-a-generic-caller-supply) and [Calls, Invocation through a cap parameter](https://github.com/e-wrks/cod-lang/blob/f804509de80e8bfca838dd45327d621e674508ce/spec/Calls.md#head-prerequisites-and-implementation-environments). [Earlier.cod](Earlier.cod) uses [v0.4.0 Calls, Incoming bindings and checked departures](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#incoming-bindings-and-checked-departures) on both installed stages.

## Customer matrix

Each cell gives the observed total with multiplying methods followed by the total with methods reading only the rate. Customer values are five units and four boxes. A dash means all three commands reject the call with an unproved supply and the provider directory stays empty.

| Arguments | Neither | Units | Boxes | Both |
| --- | ---: | ---: | ---: | ---: |
| item, box | 47 / 18 | 47 / 18 | 47 / 18 | 47 / 18 |
| box, item | — | — | — | 79 / 18 |
| item, item | — | 49 / 14 | — | 49 / 14 |
| box, box | — | — | 77 / 22 | 77 / 22 |

Both versions admit nine of sixteen. Both installed stages agree using separate concrete helpers. The fixture checks each cell in its own program and all four rows in one program.

* Moving the boxes installation into the first scope makes item, box fail without outside boxes. Four outside boxes yield 58. Ending a supply before the order fails. Calling box, item before, during and after shadowing yields 79, 130, 79.
* The receiver trace for the complete program is product/parcel, parcel/product, product/product, parcel/parcel. Returning 17 from charge instead gives four 34s without entry or customer supplies. An immediate audit read still needs audit. An unconditional units read alongside the call also needs units in the second scope, even for Freight.
* With a wider Freight ceiling permitting both symbols, the first row needs outside units for the second charge. Installing units inside charge covers each use there. An empty ceiling suffices on both rate-only receivers.
* Both symbol selection spellings discharge the requirement through a rename of the same declaration. An identically named declaration in another module leaves the real requirement in force. With five actual units the latter gives 68 instead of 47.
* An unused Boolean overload of the ordinary fee called by charge needs audit transitively, in both declaration orders. Covering that need inside charge succeeds, as does moving the overload to a separate family.
* The two calls also work through a generic relay, through named and inferred copies and through keep. Explicit arguments preserve the same correspondence. Substituting B or a fixed Items for A inside order fails at 21:21. Exchanging concrete caps at the client fails at 38:19. Both standalone commands also diagnose the independent return mismatch at 44:33 and indicate incomplete coverage.

## What the compiler retains

The [private patch](compiler.patch) changes operand checking and symbol requirements. Before it, the reconstructed [c5b4b2b trial](../cap-agreement/README.md) stops on `p()` at 14:12 even with both outer supplies. It can already run the constant body.

An actual invocation records the resolved cap parameter. A checked argument records the receiving parameter and the call site. For each canonical symbol the existing worklist starts at reached invocations without an installation there. It follows the argument links back to their callers. Each edge tests supply at that call before continuing through an enclosing cap parameter. At a concrete substitution, membership in the declared ceiling determines whether the caller owes the symbol. This includes unused permissions. A forwarded value alone starts no such demand.

In particular, the two applications of M reach A and B separately. Combining the installations first would accept box, item with no outside supplies. Charging the whole ceiling at construction would reject item, box. Ordinary immediate effects and the family union continue through the existing call edges. Open parameters stay internal to checking. The trial reuses the existing worklist and node-indexed link storage. It adds no runtime cap argument, procedure generator or adapter.

## Costs and bounds

[measure.py](measure.py) links each object, checks output and counts regional reservations. All seven runs reserve twice for 16 bytes in total. GNU size reports these object `.text` bytes on the review host.

| Program | Lines | Local procedures | Bytes |
| --- | ---: | ---: | ---: |
| Installed explicit lists, either stage | 86 | 9 | 8,659 |
| Same six concrete helpers with concrete caps, reference or trial | 88 | 9 | 8,659 |
| Unchanged proposal | 43 | 5 | 5,571 |
| Rate-only methods | 43 | 5 | 5,347 |
| Extra generic relay | 46 | 6 | 5,779 |

The concrete cap comparison adapts only the declarations, replacing the lists with two cap declarations and their uses and using the current generic introducer. The proposed object has four direct calls to one 939-byte order and two direct sites there for one 254-byte charge. The concrete object has four order bodies and two charge bodies of those sizes. This saves 3,088 bytes of caller text including alignment. The compiler's own `.text` grew by 38,064 bytes from 130,574,709 to 130,612,773, excluding path-dependent diagnostic strings.

The installed tools stop at the first cap at 5:5. Abstracting the older list to `from F` in the one-order control stops at 19:21 with no completed body. The private comparison covers ordinary local, niladic UInt64 invocation. Overloading generic charge itself with an unrelated Boolean method reaches the family profile limit at 23:21 in both standalone commands and at the generic declaration during hosting. The successful ordinary fee test above measures the existing family rule within its supported profile. Export, knowhow, transfer, mutable-local analysis and broader signatures remain outside this comparison.

## Independent replay

Use a free private build lane from the repository root with the pinned SDK, installed 1259b0c pair and GNU binutils. Keep the scratch directory for independent inspection of sources, outputs and diagnostics.

```bash
set -eu
h=workloads/level-3/cap-invocation
w=$(mktemp -d /ws/EvtWorks/cod-stages/cap-invocation.XXXXXXXX)
bash "$h/prepare.sh" "$w"
bash "$h/replay.sh" "$w"
```

The serial builds recreate the private sources and compare generated providers against the installed ones. There is no successor self-build or installation. The replay covers 4,551 commands across declaration checking, provider generation and hosting, plus seven linked executions. These include 789 invocation commands, 891 agreement, 804 forwarding, 267 admission and 1,800 earlier controls. [previous.py](previous.py) keeps the old invocation stops on the reference. On the trial the former generic bill gives 230 and 1150. Calling inside a previously cold forwarding or selection helper now requires coverage there, independently of the later bill.
