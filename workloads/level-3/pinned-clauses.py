"""Apply the #65 spelling edit only to extracted historical test inputs."""

import re
import sys
from pathlib import Path


def current(data):
    return re.sub(rb"\bwhere(\s*)\{([^{}]+)\}", rb"where\1[\2]", data)


if len(sys.argv) == 1:
    sys.stdout.buffer.write(current(sys.stdin.buffer.read()))
for argument in sys.argv[1:]:
    path = Path(argument)
    files = path.rglob("*.cod") if path.is_dir() else [path]
    for source in files:
        original = source.read_bytes()
        migrated = current(original)
        if migrated != original:
            source.write_bytes(migrated)
