# Which adjustment does the client install?

[Quote](Quote.cod) runs unchanged on the private driver. Rate declares an adjustment. Rated includes it, so installing 7 through Rated temporarily replaces Rate's 1. Audit declares its own adjustment and still reads 90. Each invocation prints 19 on entry.

| Client | First quote | Inner quote | Audit | Restored quote |
| --- | --- | --- | --- | --- |
| Install through Rate then Rated | 19 42 | 19 48 | 90 | 19 42 |
| Install through Rated then Rate | 19 42 | 19 48 | 90 | 19 42 |
| Change only the inner supply to Audit | 19 42 | 19 42 | 7 | 19 42 |

Both installation orders also work through an action formal. In a method adding Rate and ten times Audit, shadowing Rate gives 942, 948, 942. Shadowing Audit gives 942, 112, 942. Repeated inclusion through a second cap preserves the single Rate selection.

The two sources reproduce [#77](https://github.com/e-wrks/cod-lang/issues/77#issuecomment-7851040864) byte for byte. [Aliases](Aliases.cod) uses the installed lists and two independent [Rate](../cap-inclusion/Rate.cod) and [Other](../cap-inclusion/Other.cod) siblings. Both installed 1259b0c stages match the three traces. They stop at 2:5 on Quote. The [2396a80 private driver](https://github.com/e-wrks/cod-seed/tree/2396a80dda7eab443b716bc3ab450183f30cfa42/workloads/level-3/cap-inclusion) first stops at 2:12. Both private drivers stop at 7:35 on the historical method clause.

## Evidence and boundaries

This private comparison uses the v0.5.0 proposals in [Source, Cap declarations and binders](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Source.md#cap-declarations-and-binders), [Calls, Cap declarations and parameters](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Calls.md#cap-declarations-and-parameters) and [Modules, Selecting cap members](https://github.com/e-wrks/cod-lang/blob/d3b86b98b9bef20f91fae4e229f07281cb67e7df/spec/Modules.md#selecting-cap-members).

* **Admission.** Changing only the inclusion to Audit rejects the presentation at 14:5. Putting both supplies first and leaving the action idle rejects at 16:5. The installed equivalents stop at the same locations. In the private trial, a read spelled `Rated::@adjust` under a wrong cap names the written use and the defining `Client.cod::Rate::@adjust`. The cap head remains nominal. Another head with exactly the same permissions still fails at the bill argument, even for a silent method.
* **Invocation.** With Audit alone, removing the outer 1 rejects at 24:1. Invoking only in the inner scope works and gives 19 48 90. A later invocation after expiry fails. Even a silent receiver presented under Rated exposes the same obligation.
* **Lookup.** Bare `@adjust` gains no visibility. A missing installation member names `Rated::@missing` at 19:16. Reversing two distinct inclusions still reports both defining origins on a read, installation or further inclusion. An independent qualification of each origin remains valid. Duplicate direct declarations reject at the second name. The duplicate note repeats the same qualified spelling for both declarations.
* **Recovery.** Declaration checking and provider generation preserve the independent 20:33 return mismatch after the idle 16:5 rejection. Hosting can report the bad return first. As before, a name lookup failure can prevent the later return check. A missing scalar note uses a unique resolved read when available and otherwise refers to the definition. It does not reconstruct a call chain.

The [patch](compiler.patch) stores the qualifier site alongside the symbol reference. Each direct declaration has its own value-symbol node inside the cap. Resolution tracks active and finished lists, follows forward references and binds each inclusion to the original declaration. Lookup scans the selected list, and the duplicate declaration check compares each direct declaration with earlier direct declarations. This costs linear time per lookup and quadratic time for a list of direct declarations. The private recursion guard rejects unresolved chains deeper than 64 and cycles. Earlier completed lists can be reused.

The existing compiler forms the canonical incoming set and uses the defining module and declaration through checking and emission. A qualified use adds an identifier site. A direct declaration adds its name, annotation and declaration beside the list entry. A populated cap needs room for its interface rows and its retained set even in a client without an action. The patch enables the existing variable row allowance and type-key scratch for those clients. It adds one scalar diagnostic site to the module result. No new runtime table, receipt field, source rewrite or library change is involved.

Coverage is local `val @name:UInt64`, inclusion and scalar qualification in reads and installations. The earlier free-symbol inclusions remain available. The replay retains a located stop for a UInt8 member and a qualified procedure used as a scalar. It establishes no module selectors, nonempty cap export, inheritance, other member kinds or general qualified external lookup.

## Replay

Use the primary checkout, its preserved installed tools, libraries and SDK, and the serial private build lane.

```sh
d=workloads/level-3/member-origin
trial=$(mktemp -d /ws/EvtWorks/cod-stages/member-origin.XXXXXXXX)
bash "$d/prepare.sh" "$trial"
bash "$d/replay.sh" "$trial"
```

[Preparation](prepare.sh) snapshots 50 installation hashes before building the [base](baseline.sh). Its trusted seed builds the changed booter and both builds check C provider agreement. [Replay](replay.sh) prints result directories, verifies those hashes and supports `JOBS=1`. [Clients](members.py) check each source under declaration checking, provider generation and hosting. The earlier braced suite retains all inputs. Two previous syntax failures now reach name checking for an absent Rate and admission for an insufficient tax-only cap. Earlier output, handler and scoped scorer checks run separately.

The replay matched 383 cases in each mode, **1,149 commands** in total. These include 97 new controls, 94 earlier braced and ordinary cases, 96 output and handler checks and 96 scorer controls. All 203 rejected provider directories stayed empty. The separate historical NiladicOutput control still runs with 19 while declaration checking and provider generation stop at 7:5 on the import signature.

## Cost and actual entries

[Seven linked clients](links.py) and the [13 earlier links](../cap-inclusion/measure.py) run separately. An observer after binding and one at method entry recorded 1 alone when idle and 1, 20, 20, 20 for either inner installation. The earlier scorer retained 5226, 5519, 5621 and 5820 after four observed moves at each regional width.

| Client | Procedure symbols | Object .text bytes | Regional requests / bytes |
| --- | ---: | ---: | ---: |
| Installed alias control | 2 | 2,627 | 1 / 8 |
| Exact Quote or repeated inclusion | 2 | 2,627 | 1 / 8 |
| Quote with entry probes | 2 | 2,819 | 1 / 8 |
| Earlier braced Quote without the Audit read or supply | 2 | 2,435 | 1 / 8 |

The private compiler patch touches ten booter files. Its driver object .text grew from 131,414,271 to 131,657,039 bytes (+242,768). These sizes exclude diagnostic strings in .rodata. The public compiler, installed libraries and runtime are unchanged.
