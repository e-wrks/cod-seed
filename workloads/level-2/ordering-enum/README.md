# Signed ordering results

[Ordering](https://github.com/e-wrks/cod-lang/blob/9f6ed787681d3dc5766dec6941803ad8e541d475/spec/libraries/Ordering.md#public-module) fixes three codes. This control imports that enum and an ordinary comparison function so it can check the [typed enum rules](https://github.com/e-wrks/cod-lang/blob/v0.3.0/spec/Source.md#typed-enum-domains) independently of knowhow selection.

Run `--check-declarations` and `--run` on `__main__.cod` with each of `--ptr-bits 32` and `--ptr-bits 64`. The expected lines are

- `41` for local and imported results, including a negative Int8 passed by value
- `1`, `2`, `3` for the three case arms
- `42` for the limits and the implicit zero after an alias
- `1` and `71` for a successful decode and a caught TypeAssertionFailedError. Both paths read the code once.

The seven other clients should fail. Underflow, TooHigh and Overflow exceed the signed range in the declaration. Truncated and AllOnes try to turn positive integers into LT by narrowing or reinterpreting their bits. OtherDomain changes the nominal result and Unsigned requests a UInt8 argument.
