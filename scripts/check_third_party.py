"""Checks that third_party/ holds the published files of other projects, and nothing else.

Each folder has a file SOURCE with the version, and the URL and the SHA-256 of every other file.
Run it with Python 3.11 or later, from any folder: python3 scripts/check_third_party.py
"""

import hashlib
import sys
import tomllib
from pathlib import Path

HOME = Path(__file__).resolve().parent.parent / "third_party"


def problems(folder: Path) -> list[str]:
    """Returns what is wrong with the files of one folder, one line for each problem."""
    source = folder / "SOURCE"
    if not source.is_file():
        return [f"{source} is missing. Write one as in the folders beside it."]
    listed = {
        file["path"]: file["sha256"]
        for file in tomllib.loads(source.read_text(encoding="utf-8"))["files"]
    }
    found = {
        path.relative_to(folder).as_posix(): path
        for path in folder.rglob("*")
        if path.is_file() and path != source
    }
    wrong = [
        f"{folder / name} is missing. Get it from its URL in SOURCE."
        for name in listed.keys() - found.keys()
    ]
    for name, path in found.items():
        if name not in listed:
            wrong.append(f"{path} is not in SOURCE. Add its URL and SHA-256, or delete it.")
        elif (actual := hashlib.sha256(path.read_bytes()).hexdigest()) != listed[name]:
            wrong.append(f"{path} has the SHA-256 {actual}, not the one in SOURCE. Get it again.")
    return sorted(wrong)


def main() -> int:
    """Prints every problem, and returns the exit code."""
    folders = sorted(path for path in HOME.iterdir() if path.is_dir())
    if not folders:
        print(f"{HOME} has no folders.", file=sys.stderr)
        return 1
    wrong = [problem for folder in folders for problem in problems(folder)]
    for problem in wrong:
        print(problem, file=sys.stderr)
    if not wrong:
        print(f"Checked: {', '.join(folder.name for folder in folders)}.")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
