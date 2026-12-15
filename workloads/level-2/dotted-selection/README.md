# Local and dotted selection

Run `./check.sh /absolute/path/to/cod-booter` for one installation. Each case
uses declaration checking, execution and C provider generation. The script
makes private copies of the other workloads before changing their calls.

[CoD v0.4.0 named dotted calls](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/Calls.md#named-dotted-calls)
give the first applicable tier priority. Model imports only the type under
the name Ticket. Its score is 93, including through Forward, whose own
unselected score would give 54. Integer cannot score a node. Explicitly
selecting Alternative gives 97 for both spellings. A member taking one
extra argument gives 99 when that argument is present. A selected body
that cannot be checked must stop there.

The other callers read 37 from numbered stock and miss 71, count three
samples through a procedural relay, and distinguish two dictionary
entries from free counts of 96 and 97. Once counts evaluations of the
grouped receiver while joining and resolving a path. The two regional
widths come from the original callers.

The series relay still needs the nominal relation even when the method
is present. `LocalScore` has no imports and checks both lexical and regional
receivers. The plain Node variant reads 37 from its receiver and adds
56 or 60 to distinguish the two free functions.

[Fee](Fee.cod) declares a readonly field accessor. Reading
`rate.minimum_fee` gives 19. The ordinary method variant needs parentheses.
[Readings](Readings.cod) uses a fixed reference to an array of two samples.
The indexed member reads 11 and 19. Reading position two raises
`IndexOutOfBoundsError` and leaves the destination at 41 in both regions.

The [indexed priority checks](https://github.com/e-wrks/cod-lang/blob/v0.4.0/spec/libraries/Collections.md#bounds-and-indexed-destinations)
put a fixed member ahead of a fixed free function and a variadic free
function. With a variadic member and a fixed free function, the free
function gives 97. Repeating a fixed member is ambiguous. A field read also
rejects a stored field and accessor of the same spelling. These cases
exercise local readonly reads with one UInt64 selector. They do not
exercise a variadic winner or any indexed write method.

[ReadVisit](ReadVisit.cod) reduces the compiler's own call to its operand
checker. Looking up a function in the receiver's defining module needs
the graph's visit vector. The same call passes scratch arrays by slot.
The imported [procedure](Visits.cod) reads 17 through the vector, replaces
the scratch binding, and still sees 17 through the original array. The
caller sees 41 through the new binding. Fixing the binding rejects the
call even when its target is writable.
