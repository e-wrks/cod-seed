# Bound actions returning a nominal report

Run `bash workloads/level-2/nominal-action-arguments/check.sh` from the repository root after `./build.sh selfcheck`. Pass a booter path to check one installation. The script compares declaration checking, provider generation and hosted execution.

In [the desk](__main__.cod), both recorders accept an order number and a nominal Outcome. Both return a nominal Report. The first action binds both arguments before invocation. The audited action binds just the order. Its remaining arguments include a note in the same desk.

Each desk prints `1 33 171080 34 171099`. The first line precedes growth. The observer forces the desk to move before either call. The method markers 33 and 34 appear once each. The original note adds 19. Passing the new note instead adds 90, giving 171170. Installing a base of 9 after binding gives 171089 and 171108. Installing it for the first call only restores the original base for the second.

[Binding one argument](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Monad.md#binding-one-argument) preserves the declared result. The checks vary the calls while retaining every binding. They compare private, exported, aliased and renamed results, including two separate declarations named Summary. Even when backed by UInt64, a Report cannot initialize an Outcome or an ordinary UInt64 without conversion.

[Ticket](Ticket.cod) calls a stored action with a local result type. [Bill](Bill.cod) composes two [imported functions](Reports.cod) and checks their renamed result. The current booter profile still excludes opaque results on the bound path. The bootstrap seed does not read the full desk grammar.
