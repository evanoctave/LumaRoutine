"""Export all user state to one JSON document, import it back, and write a progress report.

The export is the long-term escape hatch: plain JSON, one list of rows per table, readable
without this program. It holds the database only - workspaces are files and belong to backups
(:mod:`eng.core.backup`).
"""
from __future__ import annotations

import json
import os
import sqlite3
from pathlib import Path
from typing import Any

from .. import __version__
from . import activity, backup, career, challenges, content, db, labs, mastery, projects, srs
from .app import App
from .errors import ConfirmationRequired, ContentError

FORMAT = "engos-export"


def export_data(app: App) -> dict[str, Any]:
    """Every user table as a JSON-serialisable document (see docs/DATA_MODEL.md, "Export")."""
    with db.transaction(app.conn) as conn:      # one consistent snapshot across all tables
        tables = {table: db.query_all(conn, f"SELECT * FROM {table} ORDER BY rowid") for table in db.USER_TABLES}
    return {"format": FORMAT, "schema_version": db.schema_version(app.conn), "app_version": __version__,
            "exported_at": app.now_iso(), "config": app.config, "tables": tables}


def write_private(path: Path, text: str) -> Path:
    """Write via a temporary file and rename, owner-readable only (it holds career notes)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    fd = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8") as handle:
        handle.write(text)
    os.replace(temporary, path)
    return path


def export_to_file(app: App, path: Path, confirm: bool = False) -> Path:
    if path.exists() and not confirm:
        raise ConfirmationRequired(f"{path} already exists. Choose another name or re-run with --yes to replace it.")
    return write_private(path, json.dumps(export_data(app), indent=2, ensure_ascii=False) + "\n")


def has_user_data(app: App) -> bool:
    return any(db.scalar(app.conn, f"SELECT 1 FROM {table} LIMIT 1") for table in db.USER_TABLES)


def _validate(app: App, document: Any) -> dict[str, list[dict[str, Any]]]:
    if not isinstance(document, dict) or document.get("format") != FORMAT:
        raise ContentError("This is not an Engineering OS export (missing \"format\": \"engos-export\").")
    version = document.get("schema_version")
    if isinstance(version, bool) or not isinstance(version, int) or version < 1:
        raise ContentError("The export has no valid schema_version.")
    if version > db.LATEST_VERSION:
        raise ContentError(f"The export uses schema {version}, this program understands up to {db.LATEST_VERSION}. "
                           "Upgrade engos-cli first.")
    tables = document.get("tables")
    if not isinstance(tables, dict):
        raise ContentError("The export has no 'tables' object.")
    unknown = set(tables) - set(db.USER_TABLES)
    if unknown:
        raise ContentError(f"The export has unknown tables: {', '.join(sorted(unknown))}.")
    for table, rows in tables.items():
        columns = set(db.table_columns(app.conn, table))
        if not isinstance(rows, list) or not all(isinstance(r, dict) and r for r in rows):
            raise ContentError(f"Table '{table}' must be a list of row objects.")
        extra = {key for row in rows for key in row} - columns
        if extra:
            raise ContentError(f"Table '{table}' has unknown columns: {', '.join(sorted(extra))}.")
    return tables


def import_data(app: App, document: Any, confirm: bool = False) -> dict[str, Any]:
    """Replace all user state with an export. All-or-nothing.

    The document is validated before anything is touched, a safety backup is taken when there
    is existing state, and that case needs ``confirm``. Exports from older schemas work: columns
    added since then take their defaults. Returns row counts and the safety backup path.
    """
    tables = _validate(app, document)
    safety: Path | None = None
    if has_user_data(app):
        if not confirm:
            raise ConfirmationRequired("Importing replaces ALL current progress (a safety backup is written first). "
                                       "Re-run with --yes to confirm.")
        safety = Path(backup.create_backup(app, label="pre-import")["path"])
    try:
        with db.transaction(app.conn) as conn:
            for table in reversed(db.USER_TABLES):
                conn.execute(f"DELETE FROM {table}")
            for table in db.USER_TABLES:
                for row in tables.get(table, []):
                    values = dict(row)
                    if table == "work_items":   # absolute paths differ between machines
                        values["workspace"] = str(challenges.workspace_path(app, str(values.get("item_id"))))
                    db.insert(conn, table, values)
    except (sqlite3.Error, OverflowError) as exc:
        raise ContentError(f"The export is inconsistent ({exc}); nothing was changed.") from exc
    config = document.get("config")
    if isinstance(config, dict) and not app.dirs.config_path.exists():
        write_private(app.dirs.config_path, json.dumps(config, indent=2) + "\n")
        app.config.update(config)
    return {"rows": {table: len(tables.get(table, [])) for table in db.USER_TABLES},
            "safety_backup": str(safety) if safety else None}


def import_from_file(app: App, path: Path, confirm: bool = False) -> dict[str, Any]:
    try:
        document = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise ContentError(f"Cannot read export {path}: {exc}") from exc
    return import_data(app, document, confirm)


# --------------------------------------------------------------------------- report
def _table(header: list[str], rows: list[list[Any]]) -> list[str]:
    def line(cells: list[Any]) -> str:
        return "| " + " | ".join("" if c is None else str(c).replace("|", "\\|").replace("\n", " ") for c in cells) + " |"
    return [line(header), "|" + "---|" * len(header), *(line(r) for r in rows), ""]


def progress_report(app: App) -> str:
    """A Markdown progress report built only from recorded facts; empty sections say so."""
    content.ensure_index(app)
    rows = mastery.chapter_mastery(app)
    streak, cards = activity.streak(app), srs.summary(app)
    solved = challenges.summary(app)
    out = [f"# Engineering OS progress report - {app.today_iso()}", "",
           "Mastery comes from graded quizzes, recall history, passed tests, completed labs and assessments. "
           "Reading status is self-reported and shown separately.", "",
           "## Overview", "",
           f"- Study streak: {streak.current} day(s), longest {streak.longest}, {streak.total_days} study day(s) in total",
           f"- Flashcards: {cards['cards_introduced']} introduced, {cards['mature']} mature, {cards['due_today']} due; "
           + (f"30-day recall {cards['retention_30d']} % over {cards['retention_30d_reviews']} reviews"
              if cards["retention_30d"] is not None else "no scheduled reviews in the last 30 days"),
           f"- Challenges: {solved['solved']} solved, {solved['started']} in progress, {solved['gave_up']} given up, "
           f"{solved['total']} available",
           f"- Labs: {sum(1 for e in labs.list_labs(app) if e['status'] == 'done')} completed (user statement)", "",
           "## Textbook", ""]
    out += _table(["Part", "Title", "Planned", "Written", "Read (self-reported)", "Quiz passed"],
                  [[p["number"], p["title"], p["planned"], p["written"], p["read"], p["quiz_passed"]]
                   for p in mastery.progress_by_part(app, rows)])
    out += ["## Mastery by domain", ""]
    out += _table(["Domain", "Level", "Mean", "Chapters", "With evidence"],
                  [[d["domain"], f"{d['level']} ({d['level_name']})", d["mean"], d["chapters"], d["with_evidence"]]
                   for d in mastery.domain_mastery(app, rows)])
    out += ["## Chapters with evidence", ""]
    evident = [r for r in rows if r.level > 0]
    out += _table(["Chapter", "Level", "Next step"],
                  [[f"{r.label} {r.title}", f"{r.level} ({mastery.LEVEL_NAMES[r.level]})", r.next_step] for r in evident]
                  ) if evident else ["None yet.", ""]
    out += ["## Weakest areas", ""]
    weak = mastery.weakest_areas(app, 5, rows)
    out += [f"- {w['label']} {w['title']}: {w['reason']}" for w in weak] or ["Nothing worked on yet."]
    out += ["", "## Projects", ""]
    active = projects.list_projects(app)
    out += _table(["Project", "Status", "Open tasks", "Done tasks", "Hours logged", "Next milestone"],
                  [[p["name"], p["status"], p["open_tasks"], p["done_tasks"], round(p["minutes"] / 60, 1),
                    p["next_milestone"]["title"] if p["next_milestone"] else ""] for p in active]
                  ) if active else ["None recorded.", ""]
    out += ["## Accomplishments", ""]
    claims = career.list_accomplishments(app)
    out += [f"- {a['date']} {a['title']} ({'verified by me' if a['verified_by_me'] else 'NOT verified'})"
            for a in claims] or ["None recorded."]
    return "\n".join(out) + "\n"
