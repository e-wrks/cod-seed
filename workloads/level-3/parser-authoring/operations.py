"""Run the proposed operators from an isolated monad root of a regular build."""
from pathlib import Path
import shutil
import sys


def stage(build, driver, trial):
    (trial / "bin").mkdir(parents=True)
    shutil.copy2(driver, trial / "bin/cod-booter")
    driver = trial / "bin/cod-booter"
    (trial / "bin/clang").symlink_to((build / "bin/clang").resolve())
    shutil.copytree(build / "lib/cod", trial / "lib/cod")
    for archive in (build / "lib").glob("*.a"):
        (trial / "lib" / archive.name).symlink_to(archive)
    monad = trial / "lib/cod/monad/__modu__.cod"
    released = monad.read_text()
    monad.write_text('export import "./Operations.cod" { Monad, Alternative, (>>=), (<|>) }\n'
                     'infix left 700 (<$>)\ninfix left 500 (<&>)\n' +
                     released[released.index("export data (<$>)"):released.index("# Retain the two actions")])
    return driver


if __name__ == "__main__":
    stage(*(Path(x).resolve() for x in sys.argv[1:]))
