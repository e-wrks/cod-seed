# Resolving a full path

A client selects `FullPath` from `os/path`. Its `path.canonicalize()`
procedure borrows the input and returns a readonly result in the
immediate caller's full scope. The selection also works under a rename.
[Paths, Operations](https://github.com/e-wrks/cod-lang/blob/618ca6d22e9882f3108886ec8a249d868da716ee/spec/libraries/Paths.md#operations)

Run these checks on Linux with procfs mounted at `/proc`, its host
parent at `/` and no entry at `/proc/0`. Each command prints 41 twice,
once for each input region width.

```sh
for test in Join CheckPolicy CheckMissing; do
    input="workloads/level-2/path-resolution/$test.cod"
    build/checked/bin/cod-booter --check-declarations "$input" &&
        build/checked/bin/cod-booter --run "$input"
done
```

[Join](Join.cod) builds `/.` from a filesystem root, a parsed component
and the slash operator. The canonical spelling is the single byte `/`.

[CheckPolicy](CheckPolicy.cod) uses `/proc/..` throughout. The recorded
root determines whether the parent step crosses that root.

| Recorded root | FollowHost | StayAtRoot | RejectCrossing |
| --- | --- | --- | --- |
| `/proc` | `/` | `/proc` | `IOException` |
| `/` | `/` | `/` | `/` |

The default applies again when the installing procedure returns. Changing
the input after resolution leaves the returned bytes intact.

[CheckMissing](CheckMissing.cod) retains the result for `/proc/.`, then
changes the input to `/proc/0`. The lookup raises `IOException`. The catch
reads the previous result and verifies that the failed assignment left
79 in the caller's pending destination.

[check-scopes.sh](check-scopes.sh) installs the path policy in a full
scope. Writing an outer local and returning on both paths each preserve
the caller's policy. A return of 12 on just the mismatch path leaves
the successful path missing the inner scope's result.
