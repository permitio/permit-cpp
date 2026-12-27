"""Temporary: runs test_run.py many times, and shows every Python process of a run that hangs."""

import subprocess
import sys
import time
from pathlib import Path

RUNS = 60
LIMIT = 30


def shown(command: list[str]) -> str:
    return subprocess.run(command, capture_output=True, text=True).stdout


def processes() -> list[str]:
    lines = shown(["ps", "-axo", "pid=,ppid=,etime=,command="]).splitlines()
    return [line for line in lines if "test_run.py" in line or "kit.py" in line or " -c " in line]


def main() -> None:
    times = []
    for number in range(RUNS):
        started = time.monotonic()
        with subprocess.Popen(
            [sys.executable, "-B", str(Path(__file__).with_name("test_run.py")), "-v"],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        ) as test:
            try:
                output, _ = test.communicate(timeout=LIMIT)
            except subprocess.TimeoutExpired:
                print(f"run {number} hangs", flush=True)
                for line in processes():
                    print(line, shown(["sample", line.split()[0], "1"])[:6000], flush=True)
                test.kill()
                output, _ = test.communicate()
                print(output, flush=True)
        times.append(time.monotonic() - started)
        if test.returncode:
            print(f"run {number}: exit code {test.returncode}\n{output}", flush=True)
    print(f"{RUNS} runs, {min(times):.1f} to {max(times):.1f} seconds, {sys.version}", flush=True)


main()
