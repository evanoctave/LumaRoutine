#!/usr/bin/env python3
"""Build (and where possible test) every buildable example in the textbook.

For each `Makefile` found under textbooks/**/examples, textbooks/**/solutions and
textbooks/**/lab (skeletons are only built, never tested: they are supposed to fail):

    make            must succeed
    make test       must succeed, when the Makefile has a `test` target and the directory is
                    not a lab skeleton
    make clean      always run afterwards

Directories whose Makefile needs a tool that is not installed (arm-none-eabi-gcc,
qemu-system-arm, iverilog ...) are reported as SKIP, never as OK.

Usage:
    python3 scripts/check_examples.py [PATH ...] [-j N] [--cc clang] [--san] [--timeout S]
Exit status: 0 = everything that could run passed, 1 = at least one failure.
"""
from __future__ import annotations

import argparse
import concurrent.futures as cf
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKIP_DIRS = {".git", "third_party", "build", "node_modules", "__pycache__"}
TOOL_HINTS = {
    "arm-none-eabi-": "arm-none-eabi-gcc",
    "qemu-system-arm": "qemu-system-arm",
    "qemu.mk": "arm-none-eabi-gcc",
    "iverilog": "iverilog",
    "verilator": "verilator",
    "cmake": "cmake",
}


def find_makefiles(targets: list[Path]) -> list[Path]:
    found = []
    for t in targets:
        for mk in sorted(t.rglob("Makefile")):
            rel = mk.relative_to(ROOT).parts
            if any(p in SKIP_DIRS for p in rel):
                continue
            # only the top-most Makefile of each example tree: a parent Makefile drives children
            if any((anc / "Makefile").is_file() for anc in mk.parent.parents
                   if ROOT in anc.parents and anc.name not in ("examples", "solutions", "lab")
                   and any(x in anc.relative_to(ROOT).parts for x in ("examples", "solutions", "lab"))):
                continue
            found.append(mk)
    return found


def missing_tools(mk: Path) -> list[str]:
    try:
        text = mk.read_text(errors="replace")
    except OSError:
        return []
    need = {tool for marker, tool in TOOL_HINTS.items() if marker in text}
    return sorted(t for t in need if shutil.which(t) is None)


def has_target(mk: Path, name: str) -> bool:
    text = mk.read_text(errors="replace")
    if re.search(rf"^{re.escape(name)}\s*:", text, re.M) or re.search(rf"^\.PHONY:.*\b{name}\b", text, re.M):
        return True
    return "qemu.mk" in text and name in ("test", "run", "clean")


def run(cmd: list[str], cwd: Path, timeout: int, env: dict) -> tuple[int, str]:
    try:
        p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=timeout, env=env, start_new_session=True)
        return p.returncode, p.stdout.decode("utf-8", errors="replace")
    except subprocess.TimeoutExpired as exc:
        return 124, (exc.stdout or b"").decode("utf-8", errors="replace") + f"\n[timeout after {timeout}s]"


def check(mk: Path, args) -> dict:
    d = mk.parent
    rel = d.relative_to(ROOT).as_posix()
    missing = missing_tools(mk)
    if missing:
        return {"dir": rel, "result": "SKIP", "detail": "missing: " + ", ".join(missing)}
    env = dict(os.environ, LC_ALL="C")
    make = ["make", "-s"]
    if args.cc and "qemu.mk" not in mk.read_text(errors="replace"):
        make.append(f"CC={args.cc}")
    if args.san:
        make.append("SAN=1")
    parts = d.relative_to(ROOT).parts
    is_skeleton = "lab" in parts and "solutions" not in parts
    start = time.monotonic()
    run(["make", "-s", "clean"], d, 60, env)
    rc, out = run(make, d, args.timeout, env)
    result, detail = ("OK", "built")
    if rc != 0:
        result, detail = "FAIL", "build failed"
    elif has_target(mk, "test") and not is_skeleton:
        rc, out = run(make + ["test"], d, args.timeout, env)
        if rc != 0:
            result, detail = "FAIL", f"test failed (exit {rc})"
        else:
            detail = "built, tests passed"
    elif is_skeleton:
        detail = "skeleton built (tests intentionally not run)"
    run(["make", "-s", "clean"], d, 60, env)
    return {"dir": rel, "result": result, "detail": detail, "seconds": round(time.monotonic() - start, 1),
            "output": out[-3000:] if result == "FAIL" else ""}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("paths", nargs="*")
    ap.add_argument("-j", "--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--cc", help="host C compiler to pass as CC= (for example clang)")
    ap.add_argument("--san", action="store_true", help="pass SAN=1")
    ap.add_argument("--timeout", type=int, default=300)
    ap.add_argument("-v", "--verbose", action="store_true", help="print output of failures")
    args = ap.parse_args()
    targets = [Path(p).resolve() for p in args.paths] or [ROOT / "textbooks"]
    makefiles = find_makefiles(targets)
    if not makefiles:
        print("check_examples: no Makefiles found")
        return 0
    results = []
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        for r in ex.map(lambda m: check(m, args), makefiles):
            results.append(r)
            print(f"{r['result']:4}  {r['dir']}  - {r['detail']}")
            if r["result"] == "FAIL" and args.verbose:
                print(r["output"])
    n = {k: sum(1 for r in results if r["result"] == k) for k in ("OK", "FAIL", "SKIP")}
    print(f"check_examples: {n['OK']} ok, {n['FAIL']} failed, {n['SKIP']} skipped (missing tools)")
    return 1 if n["FAIL"] else 0


if __name__ == "__main__":
    sys.exit(main())
