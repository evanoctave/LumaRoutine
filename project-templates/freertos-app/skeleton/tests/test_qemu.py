#!/usr/bin/env python3
"""Run the firmware images under QEMU and check console output and exit status.

Standard library only. Build the images first: `make emu-test` does both steps.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys

TIMEOUT_S = 30


def run(qemu: str, elf: pathlib.Path) -> tuple[int, str]:
    cmd = [qemu, "-machine", "mps2-an385", "-display", "none", "-monitor", "none",
           "-serial", "stdio", "-semihosting-config", "enable=on,target=native",
           "-icount", "shift=5", "-kernel", str(elf)]
    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=TIMEOUT_S,
                          stdin=subprocess.DEVNULL, check=False)
    return proc.returncode, proc.stdout


def check_demo(out: str) -> str | None:
    """Return a description of the problem, or None if the output is right."""
    seen = [(int(s), int(t)) for s, t in re.findall(r"^received (\d+) at tick (\d+)$", out, re.M)]
    if [s for s, _ in seen] != list(range(10)):
        return "expected messages 0..9 in order"
    # Exact values are safe only because -icount ties virtual time to executed instructions.
    gaps = [b - a for (_, a), (_, b) in zip(seen, seen[1:])]
    if any(gap != 100 for gap in gaps):
        return f"expected 100 ticks between messages, got {gaps}"
    if "done: 10 messages, 0 missed" not in out:
        return "summary line missing"
    return None


def expect(text: str):
    return lambda out: None if text in out else f"expected {text!r}"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", type=pathlib.Path, default=pathlib.Path("build"))
    ap.add_argument("--name", required=True, help="ELF file name without extension")
    ap.add_argument("--qemu", default="qemu-system-arm")
    args = ap.parse_args()

    cases = [
        ("demo", args.build, 0, check_demo),
        ("malloc-failed hook", args.build / "fault-malloc", 2,
         expect("FATAL: kernel heap allocation failed")),
        ("stack-overflow hook", args.build / "fault-stack", 3,
         expect("FATAL: stack overflow in task overflow")),
    ]
    failures = 0
    for title, directory, status, check in cases:
        try:
            code, out = run(args.qemu, directory / f"{args.name}.elf")
        except subprocess.TimeoutExpired:
            print(f"FAIL {title}: no exit within {TIMEOUT_S} s")
            failures += 1
            continue
        problem = check(out)
        if code != status:
            problem = f"exit status {code}, expected {status}"
        if problem:
            print(f"FAIL {title}: {problem}\n--- output ---\n{out}")
            failures += 1
        else:
            print(f"ok   {title}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
