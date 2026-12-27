"""Tests run.py with small programs. Start it with `python3 tests/conformance/test_run.py`."""

import contextlib
import faulthandler
import io
import json
import os
import signal
import sys
import tempfile
import unittest
import urllib.request
from pathlib import Path

import run

READS_THE_STUB = """
import json, os, sys, urllib.request
control = json.loads(os.environ["PERMIT_STUB"])["control"]
with urllib.request.urlopen(control + "/requests") as reply:
    sys.exit(7 if json.load(reply) == {"requests": []} else 1)
"""


class RunTest(unittest.TestCase):
    def test_gives_the_server_to_the_program_and_returns_its_exit_code(self) -> None:
        self.assertEqual(run.run([sys.executable, "-c", READS_THE_STUB]), 7)

    def test_passes_the_arguments_on(self) -> None:
        program = "import sys; sys.exit(0 if sys.argv[1:] == ['--filter=a b', 'c'] else 1)"
        self.assertEqual(run.run([sys.executable, "-c", program, "--filter=a b", "c"]), 0)

    def test_does_not_return_0_for_a_program_that_a_signal_ended(self) -> None:
        program = "import os, signal; os.kill(os.getpid(), signal.SIGTERM)"
        # Windows has no signals: there, the number is the exit code of the program.
        expected = signal.SIGTERM if os.name == "nt" else 128 + signal.SIGTERM
        self.assertEqual(run.run([sys.executable, "-c", program]), expected)

    def test_ends_the_server(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            line = Path(folder) / "line"
            program = f"import os; open({str(line)!r}, 'w').write(os.environ['PERMIT_STUB'])"
            self.assertEqual(run.run([sys.executable, "-c", program]), 0)
            control = json.loads(line.read_text())["control"]
        with self.assertRaises(OSError):
            urllib.request.urlopen(control + "/requests", timeout=5)

    def test_fails_if_the_program_does_not_start(self) -> None:
        with contextlib.redirect_stderr(io.StringIO()) as errors:
            self.assertEqual(run.run(["./no-such-program"]), 1)
        self.assertIn("./no-such-program", errors.getvalue())

    def test_fails_if_the_server_does_not_start(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            kit = Path(folder) / "kit.py"
            kit.write_text("import sys; sys.exit(3)")
            with contextlib.redirect_stderr(io.StringIO()) as errors:
                self.assertEqual(run.run([sys.executable, "-c", ""], kit), 1)
        self.assertIn("did not start", errors.getvalue())


if __name__ == "__main__":
    # CTest stops this test after 60 seconds, and does not say where it hangs.
    faulthandler.dump_traceback_later(50)
    unittest.main()
