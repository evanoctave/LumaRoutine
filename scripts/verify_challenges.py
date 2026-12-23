#!/usr/bin/env python3
"""Prove that challenges and firmware labs are sound.

For every directory containing a `challenge.yaml` (or a `lab.yaml` with a `verify:` block):

  1. copy the directory to a scratch location,
  2. run `commands.test` on the untouched tree  -> must FAIL  (verify.broken_must_fail)
  3. overlay the reference solution on the tree  (every file in `solution_dir` except
     SOLUTION.md / NOTES.md, same relative paths; `*.patch` files are applied with `patch -p1`)
  4. run `commands.build` (if any) then `commands.test` -> must PASS (verify.solution_must_pass)

A challenge whose `requires:` tools are not on PATH is reported as SKIP, never as PASS.

Usage:
    python3 scripts/verify_challenges.py DIR [DIR ...]     # specific challenge/lab directories (or parents)
    python3 scripts/verify_challenges.py --all             # everything in the repository
    options: -j N (parallel jobs), --json, --keep (keep scratch dirs), -v (show output of failures)

Exit status: 0 = every non-skipped item passed, 1 = at least one failure, 2 = usage problem.
Requires PyYAML.
"""
from __future__ import annotations

import argparse
import concurrent.futures as cf
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    print("verify_challenges: PyYAML is required (pip install pyyaml)", file=sys.stderr)
    sys.exit(2)

ROOT = Path(__file__).resolve().parent.parent
SKIP_DIRS = {".git", "third_party", "node_modules", ".venv", "venv", "__pycache__", "skeleton"}
NOT_OVERLAID = {"SOLUTION.md", "NOTES.md", "README.md"}
IGNORE_COPY = shutil.ignore_patterns("build", "*.o", "*.elf", "*.bin", "*.map", "__pycache__", ".pytest_cache")


def find_manifests(targets: list[Path]) -> list[Path]:
    found: list[Path] = []
    for t in targets:
        if t.is_file() and t.name in ("challenge.yaml", "lab.yaml"):
            found.append(t)
            continue
        if not t.is_dir():
            continue
        for name in ("challenge.yaml", "lab.yaml"):
            for p in t.rglob(name):
                rel = p.resolve().relative_to(t.resolve()).parts
                if any(part in SKIP_DIRS for part in rel):
                    continue
                # a manifest nested inside another item's solution/ or starter/ is not an item
                if "solution" in rel[:-1]:
                    continue
                found.append(p)
    return sorted(set(found))


def run(cmd: str, cwd: Path, timeout: int) -> tuple[int, str, float]:
    start = time.monotonic()
    env = dict(os.environ)
    env.setdefault("LC_ALL", "C")
    try:
        proc = subprocess.run(cmd, shell=True, cwd=str(cwd), stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=timeout, env=env,
                              start_new_session=True)
        out = proc.stdout.decode("utf-8", errors="replace")
        return proc.returncode, out, time.monotonic() - start
    except subprocess.TimeoutExpired as exc:
        out = (exc.stdout or b"").decode("utf-8", errors="replace")
        return 124, out + f"\n[verify_challenges] TIMEOUT after {timeout}s\n", time.monotonic() - start


def overlay_solution(sol: Path, work: Path) -> tuple[bool, str]:
    log = []
    patches = []
    for src in sorted(sol.rglob("*")):
        if not src.is_file():
            continue
        relp = src.relative_to(sol)
        if relp.name in NOT_OVERLAID and len(relp.parts) == 1:
            continue
        if src.suffix in (".patch", ".diff"):
            patches.append(src)
            continue
        dst = work / relp
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        log.append(f"overlay {relp}")
    for p in patches:
        r = subprocess.run(["patch", "-p1", "-i", str(p)], cwd=str(work), stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT)
        log.append(f"patch {p.name}: rc={r.returncode}")
        if r.returncode != 0:
            return False, "\n".join(log) + "\n" + r.stdout.decode("utf-8", errors="replace")
    if not log:
        return False, "solution directory contains nothing to overlay"
    return True, "\n".join(log)


def verify_one(manifest: Path, keep: bool) -> dict:
    res = {"path": str(manifest.parent.resolve().relative_to(ROOT)) if ROOT in manifest.resolve().parents
           else str(manifest.parent), "id": None, "status": "FAIL", "detail": "", "output": "", "seconds": 0.0}
    t0 = time.monotonic()
    try:
        with manifest.open("r", encoding="utf-8") as fh:
            m = yaml.safe_load(fh)
    except (OSError, yaml.YAMLError) as exc:
        res["detail"] = f"cannot load manifest: {exc}"
        return res
    if not isinstance(m, dict):
        res["detail"] = "manifest is not a mapping"
        return res
    res["id"] = m.get("id")
    verify = m.get("verify") or {}
    cmds = m.get("commands") or {}
    if manifest.name == "lab.yaml" and not verify:
        res.update(status="SKIP", detail="lab has no verify: block (bench lab)")
        return res
    if m.get("kind") == "design":
        res.update(status="SKIP", detail="design challenge (no automated test)")
        return res
    missing = [t for t in (m.get("requires") or []) if shutil.which(str(t)) is None]
    if missing:
        res.update(status="SKIP", detail="missing tools: " + ", ".join(missing))
        return res
    test = cmds.get("test")
    if not isinstance(test, str):
        res["detail"] = "commands.test is missing"
        return res
    timeout = int(verify.get("timeout_seconds", 120))
    src_dir = manifest.parent
    sol = src_dir / str(m.get("solution_dir", "solution"))
    scratch = Path(tempfile.mkdtemp(prefix="engos-verify-"))
    work = scratch / "work"
    try:
        shutil.copytree(src_dir, work, ignore=IGNORE_COPY, symlinks=True)
        shutil.rmtree(work / sol.name, ignore_errors=True)   # the learner never has the solution in-tree
        if cmds.get("clean"):
            run(cmds["clean"], work, timeout)

        out_all = ""
        if verify.get("broken_must_fail", True):
            rc, out, _ = run(test, work, timeout)
            out_all += f"$ {test}   (untouched tree)\n{out}\n[rc={rc}]\n"
            if rc == 0:
                res.update(detail="test PASSES on the untouched tree (it must fail)", output=out_all)
                return res
            if rc == 124:
                res.update(detail="test timed out on the untouched tree — make the failure terminate "
                                  "(use a watchdog/alarm) so the learner gets a clear FAIL", output=out_all)
                if not verify.get("allow_timeout_as_failure", False):
                    return res
        if verify.get("solution_must_pass", True):
            if not sol.is_dir():
                res.update(detail=f"solution_dir '{sol.name}' not found", output=out_all)
                return res
            ok, log = overlay_solution(sol, work)
            out_all += log + "\n"
            if not ok:
                res.update(detail="could not apply the solution", output=out_all)
                return res
            if cmds.get("clean"):
                run(cmds["clean"], work, timeout)
            if cmds.get("build"):
                rc, out, _ = run(cmds["build"], work, timeout)
                out_all += f"$ {cmds['build']}   (with solution)\n{out}\n[rc={rc}]\n"
                if rc != 0:
                    res.update(detail="build fails with the reference solution applied", output=out_all)
                    return res
            rc, out, _ = run(test, work, timeout)
            out_all += f"$ {test}   (with solution)\n{out}\n[rc={rc}]\n"
            if rc != 0:
                res.update(detail="test FAILS with the reference solution applied", output=out_all)
                return res
            # run twice: a flaky solution is a broken challenge
            rc2, out2, _ = run(test, work, timeout)
            if rc2 != 0:
                out_all += f"$ {test}   (with solution, 2nd run)\n{out2}\n[rc={rc2}]\n"
                res.update(detail="test is flaky with the reference solution (passed once, failed once)",
                           output=out_all)
                return res
        res.update(status="PASS", detail="broken fails, solution passes", output="")
        return res
    finally:
        res["seconds"] = round(time.monotonic() - t0, 2)
        if keep:
            res["scratch"] = str(scratch)
        else:
            shutil.rmtree(scratch, ignore_errors=True)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("paths", nargs="*")
    ap.add_argument("--all", action="store_true", help="verify every challenge and lab in the repo")
    ap.add_argument("-j", "--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--json", action="store_true", help="machine-readable output")
    ap.add_argument("--keep", action="store_true", help="keep scratch directories")
    ap.add_argument("-v", "--verbose", action="store_true", help="print command output for failures")
    args = ap.parse_args(argv)

    if args.all:
        targets = [ROOT]
    elif args.paths:
        targets = [Path(p).resolve() for p in args.paths]
    else:
        ap.print_usage(sys.stderr)
        return 2
    for t in targets:
        if not t.exists():
            print(f"verify_challenges: no such path: {t}", file=sys.stderr)
            return 2
    manifests = find_manifests(targets)
    if not manifests:
        print("verify_challenges: no challenge.yaml / lab.yaml found", file=sys.stderr)
        return 2

    results = []
    with cf.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futs = {pool.submit(verify_one, m, args.keep): m for m in manifests}
        for fut in cf.as_completed(futs):
            results.append(fut.result())
    results.sort(key=lambda r: r["path"])

    if args.json:
        print(json.dumps(results, indent=2))
    else:
        for r in results:
            print(f"{r['status']:4}  {r['path']}  ({r['seconds']}s)  {r['detail']}")
            if r["status"] == "FAIL" and args.verbose and r["output"]:
                tail = r["output"][-4000:]
                print("      " + tail.replace("\n", "\n      "))
        n = {s: sum(1 for r in results if r["status"] == s) for s in ("PASS", "FAIL", "SKIP")}
        print(f"verify_challenges: {n['PASS']} passed, {n['FAIL']} failed, {n['SKIP']} skipped, "
              f"{len(results)} total")
    return 1 if any(r["status"] == "FAIL" for r in results) else 0


if __name__ == "__main__":
    sys.exit(main())
