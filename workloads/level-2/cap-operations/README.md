# Selecting an action with a cap

Run the focused checks against a matching regular build.

```sh
python3 -B workloads/level-2/cap-operations/check.py build
python3 -B workloads/level-2/cap-operations/check.py build build/checked/bin/cod-booter
```

The [v0.5.2 proposals for Monad and Alternative](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/libraries/Monad.md#proposed-capabilities-for-composition)
give the operations method-local result and exit parameters. The continuation in
[Operations.cod](../../../booter/library/monad/Operations.cod) binds its own
[private argument witness](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter).
The declaration cases cover scoping and the two alternative spellings. The
hosted marker 77 in the harness runs only after a successful check.

[Select.cod](Select.cod) supplies a deliberately simple provider. It returns
one input cold. [Pair.cod](Pair.cod) uses the selected declaration in direct
call syntax. The first implementation gives 41 then 61 after editing the
targets. Returning the other formal gives 43 then 63. The public labels
stay x and y even when the provider renames its formals.

[Inheritance through caps](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#inheriting-knowhow-implementations-through-caps)
keeps the actual cap on the selection. A silent receiver under a child cap
that adds a draft needs that supply on invocation. The controls exercise
an exact implementation, a nearer ancestor, a shared ancestor through a
diamond, and a conflict between incomparable providers in either order.

This comparison exercises two already placed niladic inputs with scalar
results and no checked exits. It does not establish parser retry, generic
sequencing, or a switch of the standard monad root.

An imported fee can arrive as a short name, an alias, a qualified
inclusion or an inherited member. All name the same required symbol.
The two visible names remain usable even when only one installation is
present. Supplying a different module's fee still fails.

For a conflicting demand the checker keeps the competing declarations
and reports their contributing `extends` edges. In the six orders of
Policy, Near and Side, Near dominates Policy. The surviving origins
are Near and Side. Demand extends Join once. Removing the implementation
on Near makes its edge to Policy relevant again.

## Checking the provider before a call

[Ordinary.cod](Ordinary.cod) implements the proposed
[passability requirement](https://github.com/e-wrks/cod-lang/blob/v0.5.2/spec/Calls.md#passability-at-an-action-parameter).
The producer delivers A. Each continuation supplies its formal P. The
receiver uses a private pack K to hold that formal. The checker follows
the sole factory return through the constructor, both field writes and
the nested call. It checks the result and the two checked exit roles
before any client can make A and B coincide.

This declaration check covers the local product, constructor and method
in that order, before the implementation. Renaming private roles,
exchanging independent writes and reordering or repeating exits work.
Changing a field, the source of the passability requirement, the handoff
or the result fails even when idle. An extra operation in any of the
three bodies is outside this specialization and must be diagnosed.
These tests do not exercise a concrete call to the provider.
