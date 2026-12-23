"""Workspaces, test runs, hints and solutions for challenges - and for labs, which reuse it.

Rules this module enforces (they are what makes "solved" mean something):

* **start** copies the item into ``$ENGOS_HOME/workspaces/<id>/`` *without* its solution
  directory and *without* its hints file. The repository copy is never modified.
  A challenge is self-contained and is copied flat. A lab may use shared code through relative
  paths (``../../../../reusable-libraries``, ``../examples``, ``../common``), so its workspace
  mirrors the repository layout: the lab sits at ``workspaces/<id>/<its repository path>``,
  next to copies of the chapter's examples and ``firmware-labs/common`` and links to the
  shared libraries (see :func:`_provide_shared`).
* **test** runs the manifest's ``commands.test`` in the workspace, in its own process group,
  with the manifest timeout; the whole group is killed on timeout. Every run is recorded.
* A passing run marks the item **solved** only if it was not given up before and no file the
  manifest declares read-only (the tests) differs from the repository copy.
* **hints** are revealed one at a time; the count is recorded and never decreases.
* **solution** stays locked until the item is solved or the learner explicitly **gives up**.
  Giving up is permanent for that item: later passing runs are recorded but the status stays
  ``gave_up``, so it can never be counted as solved.
* **reset** moves the old workspace to ``workspaces/.trash/`` (nothing is deleted) and makes a
  fresh copy; history, hint count and a give-up survive a reset.
"""
from __future__ import annotations

import filecmp
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any

from . import activity, content, db
from .app import App
from .content import Item, Workable
from .errors import ConfirmationRequired, ContentError, MissingToolsError, NotFoundError, StateError

#: Stored tail of a test run's output. Enough to see the failure, small enough for the DB.
OUTPUT_LIMIT = 64 * 1024
TIMEOUT_EXIT_CODE = 124
_IGNORE_COPY = shutil.ignore_patterns("build", "build-*", "*.o", "*.obj", "*.elf", "*.bin", "*.map",
                                      "*.dSYM", "__pycache__", ".pytest_cache", "a.out")
_HINT_RE = re.compile(r"^##\s+Hint\b.*$", re.M)
_NOT_SOLUTION_FILES = {"SOLUTION.md", "NOTES.md", "README.md"}
STATUSES = ("new", "started", "solved", "gave_up")
#: Read-only shared trees a lab may reference; linked, because they are large and never built in.
SHARED_LINKS = ("reusable-libraries", "third_party")
#: Shared code that lab Makefiles may build in place; copied, so the repository stays clean.
SHARED_COPY = "firmware-labs/common"


@dataclass(frozen=True)
class WorkSpec:
    """Where an item's files are and what must be kept away from the learner."""

    item: Workable
    source_dir: Path                         # copied to the workspace
    excluded: tuple[str, ...]                # paths relative to source_dir that are not copied
    extra_files: tuple[tuple[Path, str], ...]  # (file outside source_dir, name in the workspace)
    solution_dir: Path
    hints_file: Path | None
    readonly: tuple[str, ...]
    mirrored: bool = False                   # workspace reproduces the repository layout (labs)


@dataclass(frozen=True)
class TestRun:
    __test__ = False  # not a pytest class, despite the name

    item_id: str
    command: str
    exit_code: int
    passed: bool
    timed_out: bool
    tampered: tuple[str, ...]   # read-only files that differ from the repository copy
    duration_s: float
    output: str
    status: str                 # item status after this run
    newly_solved: bool

    def to_dict(self) -> dict[str, Any]:
        return {"item_id": self.item_id, "command": self.command, "exit_code": self.exit_code,
                "passed": self.passed, "timed_out": self.timed_out, "tampered": list(self.tampered),
                "duration_s": self.duration_s, "output": self.output, "status": self.status,
                "newly_solved": self.newly_solved}


# --------------------------------------------------------------------------- lookup
def get_workable(app: App, ref: str, kind: str = "challenge") -> Workable:
    """Resolve a challenge or lab reference (exact id or unique fragment)."""
    item = content.resolve(app, ref, kind)
    assert isinstance(item, Workable)
    return item


def _relative(path: str) -> str:
    """Normalise a manifest path (``./solution/`` -> ``solution``) so exclusion cannot be missed."""
    return PurePosixPath(path).as_posix()


def spec_for(app: App, item: Workable) -> WorkSpec:
    """Compute the :class:`WorkSpec` of a challenge, a manifest lab or a chapter lab."""
    root = app.require_root()
    source = root / item.dir
    solution = (source / item.solution_dir).resolve()
    if item.kind == "challenge":
        hints = source / str(item.data.get("hints") or "hints.md")
        excluded = (_relative(item.solution_dir), _relative(str(item.data.get("hints") or "hints.md")))
        return WorkSpec(item, source, excluded, (), solution,
                        hints if hints.is_file() else None, tuple(item.data.get("readonly") or ()))
    extra: tuple[tuple[Path, str], ...] = ()
    if item.data.get("track") == "chapter":
        extra = ((root / item.path, "LAB.md"),)
    return WorkSpec(item, source, (_relative(item.solution_dir),), extra, solution, None, (), mirrored=True)


def work_row(app: App, item_id: str) -> dict[str, Any] | None:
    """The ``work_items`` row of an item, or ``None`` if it was never started."""
    return db.query_one(app.conn, "SELECT * FROM work_items WHERE item_id = ?", (item_id,))


def status_of(app: App, item_id: str) -> str:
    """``new`` | ``started`` | ``solved`` | ``gave_up``."""
    row = work_row(app, item_id)
    return row["status"] if row else "new"


def all_statuses(app: App) -> dict[str, dict[str, Any]]:
    """Every started item's row keyed by item id (one query for list views)."""
    return {r["item_id"]: r for r in db.query_all(app.conn, "SELECT * FROM work_items")}


def list_challenges(app: App, kind: str | None = None, category: str | None = None,
                    difficulty: int | None = None, status: str | None = None,
                    include_assessment_parts: bool = False) -> list[dict[str, Any]]:
    """Challenges with their status, filtered. Practical parts of assessments are challenges
    too but are hidden unless asked for - practising them would spoil the assessment."""
    content.ensure_index(app)
    rows = all_statuses(app)
    result = []
    for item in content.list_items(app, kind="challenge"):
        assert isinstance(item, content.Challenge)
        if item.data.get("origin") == "assessments" and not include_assessment_parts:
            continue
        row = rows.get(item.id)
        state = row["status"] if row else "new"
        if (kind and item.challenge_kind != kind) or (category and item.category != category) \
                or (difficulty is not None and item.difficulty != difficulty) or (status and state != status):
            continue
        result.append({"id": item.id, "title": item.title, "kind": item.challenge_kind,
                       "category": item.category, "difficulty": item.difficulty,
                       "language": item.data.get("language"), "summary": item.summary,
                       "estimated_minutes": item.data.get("estimated_minutes"),
                       "skills": item.skills, "status": state,
                       "hints_revealed": row["hints_revealed"] if row else 0, "path": item.dir})
    result.sort(key=lambda c: (c["kind"] or "", c["id"]))
    return result


# --------------------------------------------------------------------------- workspace
def workspace_path(app: App, item_id: str) -> Path:
    """Top directory of the item's workspace (see :func:`workdir` for where the learner works).
    Ids come from content files, so one that would escape
    the workspaces directory is refused."""
    if not item_id or item_id.startswith(".") or "/" in item_id or "\\" in item_id:
        raise ContentError(f"'{item_id}' cannot be used as a workspace name; fix the id in its manifest.")
    return app.dirs.workspaces / item_id


def workdir(app: App, item: Item) -> Path:
    """The directory the learner edits and the tests run in."""
    top = workspace_path(app, item.id)
    return top / item.dir if item.kind == "lab" else top


def _provide_shared(app: App, spec: WorkSpec, top: Path) -> None:
    """Give a mirrored lab workspace the shared code its relative paths expect.

    Idempotent and run before every test: links are not part of backups and break when the
    repository moves. Nothing named ``solution``/``solutions`` is ever provided.
    """
    if not spec.mirrored:
        return
    root = app.require_root()
    for name in SHARED_LINKS:
        link, target = top / name, root / name
        if link.is_symlink() and link.resolve() != target.resolve():
            link.unlink()
        if target.is_dir() and not link.exists():
            link.symlink_to(target, target_is_directory=True)
    copies = [SHARED_COPY]
    if spec.item.data.get("track") == "chapter":
        copies.append((PurePosixPath(spec.item.dir).parent / "examples").as_posix())
    for relative in copies:
        if (root / relative).is_dir() and not (top / relative).exists():
            shutil.copytree(root / relative, top / relative, ignore=_IGNORE_COPY, symlinks=True)


def _copy_fresh(spec: WorkSpec, dest: Path) -> None:
    if not spec.source_dir.is_dir():
        raise ContentError(f"{spec.item.id}: directory {spec.source_dir} does not exist in the repository.")
    excluded = set(spec.excluded)

    def ignore(directory: str, names: list[str]) -> set[str]:
        skipped = set(_IGNORE_COPY(directory, names))
        inside = Path(directory).relative_to(spec.source_dir)
        skipped |= {name for name in names if (inside / name).as_posix() in excluded}
        return skipped

    shutil.copytree(spec.source_dir, dest, ignore=ignore, symlinks=True)
    for source, name in spec.extra_files:
        if source.is_file():
            shutil.copy2(source, dest / name)


def start(app: App, item: Workable) -> dict[str, Any]:
    """Create the workspace (idempotent). Returns ``{"workspace": Path, "created": bool, "status": …}``.

    Starting again never overwrites existing work; use :func:`reset` for a fresh copy.
    """
    spec = spec_for(app, item)
    dest, work = workspace_path(app, item.id), workdir(app, item)
    row = work_row(app, item.id)
    created = False
    if not work.exists():
        work.parent.mkdir(parents=True, exist_ok=True)
        _copy_fresh(spec, work)
        created = True
    _provide_shared(app, spec, dest)
    with db.transaction(app.conn) as conn:
        if row is None:
            db.insert(conn, "work_items", {"item_id": item.id, "item_kind": item.kind, "workspace": str(dest),
                                           "status": "started", "started_at": app.now_iso()})
            activity.log_event(app, "work_start", item.id, {"kind": item.kind})
        elif row["workspace"] != str(dest):
            db.update(conn, "work_items", {"workspace": str(dest)}, "item_id = ?", (item.id,))
    return {"workspace": work, "created": created, "status": status_of(app, item.id)}


def _require_started(app: App, item: Item) -> dict[str, Any]:
    row = work_row(app, item.id)
    if row is None:
        raise StateError(f"{item.id} has not been started. Run: eng {item.kind} start {item.id}")
    return row


def reset(app: App, item: Workable, confirm: bool = False) -> dict[str, Any]:
    """Replace the workspace with a fresh copy; the old one is moved to ``workspaces/.trash``."""
    row = _require_started(app, item)
    if not confirm:
        raise ConfirmationRequired(
            f"Resetting {item.id} replaces your workspace with a fresh copy (the current one is "
            "moved to workspaces/.trash, not deleted). Re-run with --yes to confirm.")
    dest = workspace_path(app, item.id)
    moved_to: Path | None = None
    if dest.exists():
        trash = app.dirs.workspaces / ".trash"
        trash.mkdir(parents=True, exist_ok=True)
        base = f"{item.id}-{app.now().strftime('%Y%m%dT%H%M%SZ')}"
        moved_to, suffix = trash / base, 1
        while moved_to.exists():
            suffix += 1
            moved_to = trash / f"{base}-{suffix}"
        shutil.move(str(dest), str(moved_to))
    spec, work = spec_for(app, item), workdir(app, item)
    work.parent.mkdir(parents=True, exist_ok=True)
    _copy_fresh(spec, work)
    _provide_shared(app, spec, dest)
    with db.transaction(app.conn) as conn:
        db.update(conn, "work_items", {"reset_count": row["reset_count"] + 1, "workspace": str(dest)},
                  "item_id = ?", (item.id,))
        activity.log_event(app, "work_reset", item.id, {})
    return {"workspace": work, "previous": moved_to}


# --------------------------------------------------------------------------- running tests
def missing_tools(item: Workable) -> list[str]:
    """Executables from the manifest's ``requires`` that are not on PATH."""
    return [tool for tool in item.requires if shutil.which(tool) is None]


def platform_supported(item: Item) -> bool:
    """False only when the manifest lists host platforms and this one is not among them."""
    platforms = {str(p).lower() for p in item.data.get("platforms") or []}
    host = {"linux", "macos"} & platforms
    if not host:
        return True
    return ("macos" if sys.platform == "darwin" else "linux") in host


def run_command(command: str, cwd: Path, timeout: int) -> tuple[int, str, float, bool]:
    """Run a shell command in its own process group.

    Returns ``(exit code, output tail, seconds, timed out)``. stdout+stderr go to a temporary
    file rather than a pipe: a runaway test cannot exhaust memory, and a background child that
    keeps the pipe open cannot make us wait past the shell's exit.
    """
    env = dict(os.environ)
    env.setdefault("LC_ALL", "C")
    # Python validates .pyc files by size and whole-second mtime, so a quick same-length fix
    # (``-`` to ``+``) could be tested against the old bytecode. Do not write any.
    env.setdefault("PYTHONDONTWRITEBYTECODE", "1")
    started = time.monotonic()
    timed_out = False
    with tempfile.TemporaryFile() as log:
        proc = subprocess.Popen(command, shell=True, cwd=str(cwd), stdin=subprocess.DEVNULL,
                                stdout=log, stderr=subprocess.STDOUT, env=env, start_new_session=True)
        try:
            code = proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            code = TIMEOUT_EXIT_CODE
        finally:
            # Kill whatever is left of the group (always on timeout; stragglers otherwise).
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except (ProcessLookupError, PermissionError):
                pass
            proc.wait()
        seconds = time.monotonic() - started
        log.seek(0, os.SEEK_END)
        size = log.tell()
        log.seek(max(0, size - OUTPUT_LIMIT))
        output = log.read().decode("utf-8", errors="replace")
        if size > OUTPUT_LIMIT:
            output = f"[… {size - OUTPUT_LIMIT} earlier bytes not shown …]\n" + output
    if timed_out:
        output += f"\n[eng] TIMEOUT: the command did not finish within {timeout} s and was killed.\n"
    return code, output, round(seconds, 3), timed_out


def _files_under(base: Path, relative: str) -> list[str]:
    target = base / relative
    if target.is_dir():
        return sorted(str(p.relative_to(base)) for p in target.rglob("*") if p.is_file())
    return [relative]


def tampered_files(spec: WorkSpec, workspace: Path) -> list[str]:
    """Declared read-only files whose workspace copy is missing or differs from the repository."""
    changed = []
    for entry in spec.readonly:
        for relative in _files_under(spec.source_dir, entry):
            original, copy = spec.source_dir / relative, workspace / relative
            if not original.is_file():
                continue
            if not copy.is_file() or not filecmp.cmp(original, copy, shallow=False):
                changed.append(relative)
    return changed


def run_tests(app: App, item: Workable, timeout: int | None = None) -> TestRun:
    """Run the item's test command in its workspace, record the run, update the status."""
    row = _require_started(app, item)
    command = item.test_command
    if not command:
        raise ContentError(f"{item.id} has no automated test (no commands.test in its manifest). "
                           "Follow the test procedure in its README instead.")
    workspace = workdir(app, item)
    if not workspace.is_dir():
        raise StateError(f"The workspace {workspace} is missing. Run: eng {item.kind} reset {item.id} --yes")
    missing = missing_tools(item)
    if missing:
        raise MissingToolsError(missing)
    spec = spec_for(app, item)
    _provide_shared(app, spec, workspace_path(app, item.id))
    tampered = tampered_files(spec, workspace)
    code, output, seconds, timed_out = run_command(command, workspace, timeout or item.timeout_seconds)
    passed = code == 0 and not timed_out
    counts = passed and not tampered
    newly_solved = counts and row["status"] == "started"
    with db.transaction(app.conn) as conn:
        db.insert(conn, "test_runs", {
            "item_id": item.id, "ts": app.now_iso(), "command": command, "exit_code": code,
            "passed": int(passed), "timed_out": int(timed_out), "tampered": int(bool(tampered)),
            "duration_s": seconds, "output": output})
        activity.log_event(app, "test_run", item.id, {"passed": passed, "exit_code": code})
        if newly_solved:
            db.update(conn, "work_items", {"status": "solved", "solved_at": app.now_iso(),
                                           "hints_at_solve": row["hints_revealed"]}, "item_id = ?", (item.id,))
            activity.log_event(app, "solved", item.id, {"kind": item.kind, "hints": row["hints_revealed"]})
    return TestRun(item.id, command, code, passed, timed_out, tuple(tampered), seconds, output,
                   status_of(app, item.id), newly_solved)


def test_history(app: App, item_id: str, limit: int = 20, with_output: bool = False) -> list[dict[str, Any]]:
    """Recorded runs of an item, newest first."""
    columns = "id, ts, command, exit_code, passed, timed_out, tampered, duration_s" + (", output" if with_output else "")
    return db.query_all(app.conn, f"SELECT {columns} FROM test_runs WHERE item_id = ? ORDER BY id DESC LIMIT ?",
                        (item_id, limit))


def has_counting_pass(app: App, item_id: str) -> bool:
    """True if any recorded run passed with untouched read-only files."""
    return bool(db.scalar(app.conn, "SELECT 1 FROM test_runs WHERE item_id = ? AND passed = 1 AND tampered = 0 "
                                    "LIMIT 1", (item_id,)))


# --------------------------------------------------------------------------- hints
def parse_hints(text: str) -> list[str]:
    """Split a hints file into its ``## Hint N`` sections (heading included)."""
    starts = [m.start() for m in _HINT_RE.finditer(text)]
    return [text[a:b].strip() for a, b in zip(starts, [*starts[1:], len(text)])]


def load_hints(app: App, item: Workable) -> list[str]:
    spec = spec_for(app, item)
    if spec.hints_file is None:
        return []
    try:
        return parse_hints(spec.hints_file.read_text(encoding="utf-8", errors="replace"))
    except OSError:
        return []


def revealed_hints(app: App, item: Workable) -> list[str]:
    """The hints already revealed for this item (nothing new is revealed)."""
    row = work_row(app, item.id)
    return load_hints(app, item)[: row["hints_revealed"]] if row else []


def reveal_hint(app: App, item: Workable) -> dict[str, Any]:
    """Reveal the next hint and record it.

    Returns ``{"number", "total", "text", "new"}``; when every hint is already revealed the
    last one is returned again with ``new`` False.
    """
    row = _require_started(app, item)
    hints = load_hints(app, item)
    if not hints:
        raise NotFoundError(f"{item.id} has no hints.")
    shown = row["hints_revealed"]
    if shown >= len(hints):
        return {"number": len(hints), "total": len(hints), "text": hints[-1], "new": False}
    with db.transaction(app.conn) as conn:
        db.update(conn, "work_items", {"hints_revealed": shown + 1}, "item_id = ?", (item.id,))
        activity.log_event(app, "hint", item.id, {"number": shown + 1, "of": len(hints)})
    return {"number": shown + 1, "total": len(hints), "text": hints[shown], "new": True}


# --------------------------------------------------------------------------- give up / solution
def give_up(app: App, item: Workable, confirm: bool = False) -> dict[str, Any]:
    """Record that the learner gave up (permanent) which unlocks the solution."""
    row = _require_started(app, item)
    if row["status"] == "solved":
        raise StateError(f"{item.id} is already solved; the solution is unlocked (eng {item.kind} solution {item.id}).")
    if row["status"] == "gave_up":
        return row
    if not confirm:
        raise ConfirmationRequired(
            f"Giving up on {item.id} unlocks the solution and is permanent: it will never count as "
            f"solved. Consider 'eng {item.kind} hint {item.id}' first. Re-run with --yes to confirm.")
    with db.transaction(app.conn) as conn:
        db.update(conn, "work_items", {"status": "gave_up", "gave_up_at": app.now_iso()}, "item_id = ?", (item.id,))
        activity.log_event(app, "gave_up", item.id, {"hints": row["hints_revealed"]})
    return work_row(app, item.id) or row


def solution(app: App, item: Workable) -> dict[str, Any]:
    """Return the reference solution - only once the item is solved or given up.

    Result: ``{"directory": Path, "text": str | None, "files": [relative paths]}`` where
    ``text`` is SOLUTION.md / NOTES.md / solutions.md when present.
    """
    row = work_row(app, item.id)
    state = row["status"] if row else "new"
    # Bench labs have no test that could unlock the solution; the completion statement does.
    completed_bench_lab = (item.kind == "lab" and not item.test_command and bool(db.scalar(
        app.conn, "SELECT 1 FROM lab_completions WHERE lab_id = ? LIMIT 1", (item.id,))))
    if state not in ("solved", "gave_up") and not completed_bench_lab:
        raise StateError(
            f"The solution of {item.id} is locked until its tests pass (eng {item.kind} test {item.id}) "
            f"or you give up (eng {item.kind} giveup {item.id}). Hints: eng {item.kind} hint {item.id}")
    spec = spec_for(app, item)
    if not spec.solution_dir.is_dir():
        raise NotFoundError(f"{item.id} has no solution directory in the repository ({spec.solution_dir}).")
    text = None
    for name in ("SOLUTION.md", "NOTES.md", "solutions.md"):
        candidate = spec.solution_dir / name
        if candidate.is_file():
            text = candidate.read_text(encoding="utf-8", errors="replace")
            break
    files = sorted(str(p.relative_to(spec.solution_dir)) for p in spec.solution_dir.rglob("*")
                   if p.is_file() and not (p.parent == spec.solution_dir and p.name in _NOT_SOLUTION_FILES)
                   and "build" not in p.relative_to(spec.solution_dir).parts)
    if row and row["solution_viewed_at"] is None:
        with db.transaction(app.conn) as conn:
            db.update(conn, "work_items", {"solution_viewed_at": app.now_iso()}, "item_id = ?", (item.id,))
            activity.log_event(app, "solution_viewed", item.id, {"status": state})
    return {"directory": spec.solution_dir, "text": text, "files": files}


def summary(app: App) -> dict[str, int]:
    """Challenge counts by status (assessment parts excluded)."""
    counts = {state: 0 for state in STATUSES}
    for challenge in list_challenges(app):
        counts[challenge["status"]] += 1
    counts["total"] = sum(counts.values())
    return counts
