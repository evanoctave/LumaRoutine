"""Backups of the user data directory: create, list, verify, restore, rotate.

An archive ``backups/engos-backup-<UTC stamp>[-label].tar.gz`` contains ``manifest.json``,
``engos.db`` (a consistent copy made with the sqlite3 backup API, minus the rebuildable
``idx_*`` cache), ``config.json`` and ``workspaces/`` (without ``.trash``). Archives are written
under a temporary name and renamed when complete, so a crash never leaves a plausible-looking
half backup. Copy the directory to another disk: a backup next to the data is not a backup
against disk failure.
"""
from __future__ import annotations

import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import sqlite3
import tarfile
import tempfile
from pathlib import Path, PurePosixPath
from typing import Any

from .. import __version__
from . import activity, content, db
from .app import App, load_config, parse_iso
from .errors import ConfirmationRequired, ContentError, NotFoundError

_NAME_RE = re.compile(r"^engos-backup-(\d{8}T\d{6}Z)(?:-(\d+))?(?:-([a-z][a-z0-9-]*))?\.tar\.gz$")
_LABEL_RE = re.compile(r"^[a-z][a-z0-9-]*$")
FORMAT = "engos-backup"


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def _link_stays_inside(name: str, target: str) -> bool:
    """True for a relative symlink that resolves inside the archive's ``workspaces`` tree."""
    if target.startswith("/"):
        return False
    depth: list[str] = list(PurePosixPath(name).parent.parts)
    for piece in PurePosixPath(target).parts:
        if piece == "..":
            if len(depth) <= 1:
                return False
            depth.pop()
        elif piece != ".":
            depth.append(piece)
    return True


def _snapshot_without_index(app: App, dest: Path) -> None:
    db.snapshot(app.conn, dest)
    conn = sqlite3.connect(str(dest), isolation_level=None)
    try:
        names = [r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE 'idx\\_%' "
                                            "ESCAPE '\\' ORDER BY name <> 'idx_search'")]
        for name in names:       # idx_search first: dropping it removes its FTS5 shadow tables
            with contextlib.suppress(sqlite3.OperationalError):
                conn.execute(f"DROP TABLE IF EXISTS {name}")
        conn.execute("PRAGMA journal_mode = DELETE")
        conn.execute("VACUUM")
    finally:
        conn.close()


def create_backup(app: App, label: str | None = None, rotate: bool = False) -> dict[str, Any]:
    """Write a backup and return its description plus ``skipped`` (files that cannot be archived,
    such as sockets and symlinks leaving the workspaces). ``rotate`` applies the retention policy."""
    if label is not None and not _LABEL_RE.match(label):
        raise ValueError("label must be lower-case letters, digits and dashes, starting with a letter")
    app.dirs.backups.mkdir(parents=True, exist_ok=True)
    stamp = app.now().strftime("%Y%m%dT%H%M%SZ")
    suffix = f"-{label}" if label else ""
    dest, counter = app.dirs.backups / f"engos-backup-{stamp}{suffix}.tar.gz", 1
    while dest.exists():
        counter += 1
        dest = app.dirs.backups / f"engos-backup-{stamp}-{counter}{suffix}.tar.gz"
    skipped: list[str] = []
    partial = dest.with_name(f".{dest.name}.partial")
    try:
        with tempfile.TemporaryDirectory(prefix="engos-backup-") as scratch:
            snapshot = Path(scratch) / "engos.db"
            _snapshot_without_index(app, snapshot)
            manifest = {"format": FORMAT, "created_at": app.now_iso(), "app_version": __version__,
                        "schema_version": db.schema_version(app.conn), "db_sha256": _sha256(snapshot), "label": label}

            def keep(info: tarfile.TarInfo) -> tarfile.TarInfo | None:
                if info.name == "workspaces/.trash":
                    return None
                if info.issym() and app.root is not None and info.linkname.startswith(f"{app.root}/"):
                    return None         # link to a shared library; recreated before each test run
                if info.issym() and not _link_stays_inside(info.name, info.linkname) \
                        or not (info.isreg() or info.isdir() or info.issym() or info.islnk()):
                    skipped.append(info.name)
                    return None
                return info

            fd = os.open(partial, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
            with os.fdopen(fd, "wb") as raw, tarfile.open(fileobj=raw, mode="w:gz") as tar:
                text = json.dumps(manifest, indent=2).encode()
                info = tarfile.TarInfo("manifest.json")
                info.size, info.mode, info.mtime = len(text), 0o600, int(app.now().timestamp())
                tar.addfile(info, io.BytesIO(text))
                tar.add(snapshot, "engos.db")
                if app.dirs.config_path.is_file():
                    tar.add(app.dirs.config_path, "config.json")
                if app.dirs.workspaces.is_dir():
                    tar.add(app.dirs.workspaces, "workspaces", filter=keep)
        os.replace(partial, dest)
    finally:
        partial.unlink(missing_ok=True)
    activity.log_event(app, "backup", dest.name, {"label": label})
    removed = prune(app) if rotate else []
    return {**_describe(dest), "skipped": skipped, "removed": removed}


def _describe(path: Path) -> dict[str, Any]:
    match = _NAME_RE.match(path.name)
    assert match is not None
    s = match.group(1)
    created = f"{s[:4]}-{s[4:6]}-{s[6:8]}T{s[9:11]}:{s[11:13]}:{s[13:15]}Z"
    return {"name": path.name, "path": str(path), "created_at": created, "label": match.group(3),
            "sequence": int(match.group(2) or 1), "size": path.stat().st_size}


def list_backups(app: App) -> list[dict[str, Any]]:
    """Backups in the backups directory, newest first."""
    if not app.dirs.backups.is_dir():
        return []
    found = [_describe(p) for p in app.dirs.backups.iterdir() if p.is_file() and _NAME_RE.match(p.name)]
    return sorted(found, key=lambda b: (b["created_at"], b["sequence"], b["name"]), reverse=True)


def find_backup(app: App, ref: str) -> Path:
    """A path, a backup file name, or ``latest``."""
    if ref == "latest":
        available = list_backups(app)
        if not available:
            raise NotFoundError("There are no backups yet.")
        return Path(available[0]["path"])
    for candidate in (Path(ref).expanduser(), app.dirs.backups / ref):
        if candidate.is_file():
            return candidate
    raise NotFoundError(f"No backup '{ref}' (looked in {app.dirs.backups}).")


# --------------------------------------------------------------------------- verify
def _unpack(path: Path, dest: Path) -> dict[str, Any]:
    """Extract an archive into the empty directory ``dest`` after checking every member.

    Archives can come from another machine, so names are never trusted: only regular files,
    directories and inward links below the four expected top-level names are accepted.
    """
    with tarfile.open(path, "r:gz") as tar:
        members = tar.getmembers()
        for member in members:
            parts = PurePosixPath(member.name).parts
            bad_path = not parts or member.name.startswith("/") or ".." in parts \
                or parts[0] not in ("manifest.json", "engos.db", "config.json", "workspaces")
            bad_link = (member.issym() and not _link_stays_inside(member.name, member.linkname)) \
                or (member.islnk() and (".." in PurePosixPath(member.linkname).parts
                                        or PurePosixPath(member.linkname).parts[:1] != ("workspaces",)))
            if bad_path or bad_link or not (member.isreg() or member.isdir() or member.issym() or member.islnk()):
                raise ContentError(f"{path.name}: refusing unsafe archive member '{member.name}'.")
        if hasattr(tarfile, "data_filter"):
            tar.extractall(dest, members=members, filter="data")
        else:
            tar.extractall(dest, members=members)
    manifest_path, database = dest / "manifest.json", dest / "engos.db"
    if not manifest_path.is_file() or not database.is_file():
        raise ContentError(f"{path.name}: manifest.json or engos.db is missing; this is not a complete backup.")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if not isinstance(manifest, dict) or manifest.get("format") != FORMAT:
        raise ContentError(f"{path.name}: not an Engineering OS backup.")
    if _sha256(database) != manifest.get("db_sha256"):
        raise ContentError(f"{path.name}: the database checksum does not match the manifest.")
    conn = sqlite3.connect(str(database))
    try:
        verdict = conn.execute("PRAGMA integrity_check").fetchone()[0]
        version = db.schema_version(conn)
    finally:
        conn.close()
    if verdict != "ok":
        raise ContentError(f"{path.name}: SQLite integrity check failed: {verdict}")
    if not 1 <= version <= db.LATEST_VERSION:
        raise ContentError(f"{path.name}: database schema {version} is not supported by this program "
                           f"(up to {db.LATEST_VERSION}); upgrade engos-cli first.")
    return manifest


def _checked_unpack(path: Path, dest: Path) -> dict[str, Any]:
    try:
        return _unpack(path, dest)
    except (tarfile.TarError, OSError, EOFError, ValueError, sqlite3.DatabaseError) as exc:
        raise ContentError(f"{path.name}: the backup is damaged ({exc}).") from exc


def verify_backup(path: Path) -> dict[str, Any]:
    """Fully read and check an archive. Returns ``{"ok", "problem", "manifest"}``; never raises
    for a bad archive."""
    with tempfile.TemporaryDirectory(prefix="engos-verify-") as scratch:
        try:
            return {"ok": True, "problem": None, "manifest": _checked_unpack(path, Path(scratch))}
        except ContentError as exc:
            return {"ok": False, "problem": str(exc), "manifest": None}


# --------------------------------------------------------------------------- restore
def restore_backup(app: App, path: Path, confirm: bool = False) -> dict[str, Any]:
    """Replace the user data with a backup.

    The archive is verified first; then a ``pre-restore`` safety backup is written; then the
    database is restored through the open connection (safe with other readers), the current
    workspaces are moved to ``workspaces/.trash`` and the archived ones put in place.
    """
    with tempfile.TemporaryDirectory(prefix=".restore-", dir=app.dirs.home) as scratch:
        staging = Path(scratch)
        manifest = _checked_unpack(path, staging)
        if not confirm:
            raise ConfirmationRequired(
                f"Restoring {path.name} (made {manifest.get('created_at')}) replaces ALL current progress, settings and "
                "workspaces. A safety backup is written first. Re-run with --yes to confirm.")
        safety = create_backup(app, label="pre-restore")
        source = sqlite3.connect(str(staging / "engos.db"))
        try:
            source.backup(app.conn)
        finally:
            source.close()
        app.conn.execute("PRAGMA journal_mode = WAL")
        db.migrate(app.conn, app.dirs.backups)
        content.invalidate(app)
        trash = app.dirs.workspaces / ".trash" / f"pre-restore-{app.now().strftime('%Y%m%dT%H%M%SZ')}"
        for entry in list(app.dirs.workspaces.iterdir()) if app.dirs.workspaces.is_dir() else []:
            if entry.name != ".trash":
                trash.mkdir(parents=True, exist_ok=True)
                target, counter = trash / entry.name, 1
                while target.exists():
                    counter += 1
                    target = trash / f"{entry.name}-{counter}"
                shutil.move(str(entry), str(target))
        if (staging / "workspaces").is_dir():
            for entry in list((staging / "workspaces").iterdir()):
                shutil.move(str(entry), str(app.dirs.workspaces / entry.name))
        for row in db.query_all(app.conn, "SELECT item_id FROM work_items"):   # the home may have moved
            db.update(app.conn, "work_items", {"workspace": str(app.dirs.workspaces / row["item_id"])},
                      "item_id = ?", (row["item_id"],))
        if (staging / "config.json").is_file():
            os.replace(staging / "config.json", app.dirs.config_path)
        app.config, app.config_problem = load_config(app.dirs.config_path)
        activity.log_event(app, "restore", path.name, {"safety_backup": safety["name"]})
    return {"restored": path.name, "created_at": manifest.get("created_at"), "safety_backup": safety["path"]}


# --------------------------------------------------------------------------- rotation
def rotation_plan(backups: list[dict[str, Any]], keep_last: int, keep_monthly: int) -> list[dict[str, Any]]:
    """Pure policy: which of ``backups`` (newest first) to delete. Kept: the newest
    ``keep_last``, and the newest of each of the ``keep_monthly`` most recent months present.
    At least one backup is always kept."""
    keep = {b["name"] for b in backups[:max(1, keep_last)]}
    months: list[str] = []
    for entry in backups:
        month = entry["created_at"][:7]
        if month not in months:
            months.append(month)
            if len(months) <= keep_monthly:
                keep.add(entry["name"])
    return [b for b in backups if b["name"] not in keep]


def prune(app: App, keep_last: int | None = None, keep_monthly: int | None = None,
          dry_run: bool = False) -> list[str]:
    """Apply the rotation policy (settings ``backup_keep_last`` / ``backup_keep_monthly``) and
    return the names removed (or that would be, with ``dry_run``)."""
    last = app.int_setting("backup_keep_last") if keep_last is None else keep_last
    monthly = app.int_setting("backup_keep_monthly") if keep_monthly is None else keep_monthly
    doomed = rotation_plan(list_backups(app), last, monthly)
    if not dry_run:
        for entry in doomed:
            Path(entry["path"]).unlink(missing_ok=True)
    return [entry["name"] for entry in doomed]


def last_backup_age_days(app: App) -> int | None:
    """Whole days since the newest backup, or ``None`` when there is none (for reminders)."""
    available = list_backups(app)
    if not available:
        return None
    return max(0, (app.now() - parse_iso(available[0]["created_at"])).days)
