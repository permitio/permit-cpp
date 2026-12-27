"""Writes the text of the public headers to api/permit-cpp.txt, without comments and empty lines.

A pull request that changes the public API changes that file too, so a reviewer sees it. Run this
after an intended change: python3 scripts/api_snapshot.py
"""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SNAPSHOT = ROOT / "api/permit-cpp.txt"

# Texts come before comments, because a URL in one has two slashes. The apostrophe in 1'000 is none.
_TOKENS = re.compile(
    r"""
    (?P<text>
        R"(?P<mark>[^(\s]*)\(.*?\)(?P=mark)"
        | "(?:\\.|[^"\\\n])*"
        | (?<![0-9A-Za-z])'(?:\\.|[^'\\\n])+'
    )
    | //[^\n]*
    | /\*.*?\*/
    """,
    re.DOTALL | re.VERBOSE,
)


def without_comments(code: str) -> str:
    """Returns the code without its comments, its empty lines and the spaces at the end of lines."""
    bare = _TOKENS.sub(lambda token: token["text"] or " ", code)
    return "".join(f"{line.rstrip()}\n" for line in bare.splitlines() if line.strip())


def headers(root: Path = ROOT) -> dict[str, str]:
    """Returns the text of each public header, by the name that a customer includes."""
    include = root / "include"
    return {
        path.relative_to(include).as_posix(): without_comments(path.read_text(encoding="utf-8"))
        for path in sorted(include.glob("permit/**/*.h"))
    }


def snapshot(root: Path = ROOT) -> str:
    """Returns the text of all public headers, one after the other."""
    return "\n".join(f"==> {name} <==\n{text}" for name, text in headers(root).items())


if __name__ == "__main__":
    SNAPSHOT.parent.mkdir(exist_ok=True)
    SNAPSHOT.write_text(snapshot(), encoding="utf-8", newline="\n")
    print(f"Wrote {SNAPSHOT.relative_to(ROOT)}.")
