#!/usr/bin/env python3
"""Runs a program with the stub server of the wire cases.

python3 tests/conformance/run.py build/dev/tests/permit_conformance --gtest_filter='*/tenants_*'
"""

import os
import subprocess
import sys
from collections.abc import Sequence
from pathlib import Path

KIT = Path(__file__).resolve().parents[2] / "api-specs" / "kit.py"


def run(command: Sequence[str], kit: Path = KIT) -> int:
    """Starts the server, and then the program with its addresses in PERMIT_STUB.

    Returns:
        The exit code of the program, or 1 if the server or the program does not start.
    """
    # The server ends when its input ends, so it never stays after this process.
    server = subprocess.Popen(
        [sys.executable, "-B", str(kit), "stub", "--until-eof"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
    )
    with server:
        assert server.stdout is not None
        ready_line = server.stdout.readline().strip()
        if not ready_line:
            print("run.py: the stub server did not start", file=sys.stderr)
            return 1
        try:
            program = subprocess.run(command, env={**os.environ, "PERMIT_STUB": ready_line})
        except OSError as error:
            print(f"run.py: cannot start {command[0]}: {error.strerror}", file=sys.stderr)
            return 1
    # A negative code is the signal that ended the program.
    return program.returncode if program.returncode >= 0 else 128 - program.returncode


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: run.py <program> [arguments]")
    sys.exit(run(sys.argv[1:]))
