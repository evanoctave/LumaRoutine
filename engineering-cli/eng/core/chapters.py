"""Textbook navigation and the learner's own bookkeeping for chapters.

Reading status and the exercise checklist are **self-reported** conveniences (they answer
"where was I?"). They are deliberately not used as mastery evidence - see
:mod:`eng.core.mastery`.
"""
from __future__ import annotations

import re
from typing import Any, Sequence

from . import activity, content, db, textutil
from .app import App
from .content import Chapter, Part
from .errors import NotFoundError

READING_STATUSES = ("unread", "reading", "read")

#: Suggested order for the embedded/firmware lane, from textbooks/TABLE_OF_CONTENTS.md:
#: Part 1 -> Part 3 (ch. 1-3, 7-9) -> Part 4 -> Part 5 -> Part 6; Part 2 runs in parallel with
#: the flagship project, so it follows here, then the rest of Part 3 and Part 7. Each entry is
#: (part number, chapter numbers or None for the whole part). ``config.json`` key ``lane``
#: overrides it with the same structure, e.g. [[1, null], [3, [1, 2, 3]]].
DEFAULT_LANE: tuple[tuple[int, tuple[int, ...] | None], ...] = (
    (1, None), (3, (1, 2, 3, 7, 8, 9)), (4, None), (5, None), (6, None), (2, None), (3, None), (7, None),
)
_EXERCISE_HEADING_RE = re.compile(r"^(?:exercise\s+)?(\d+)\b", re.I)


def get_chapter(app: App, ref: str) -> Chapter:
    """Resolve a chapter id, shorthand (``4.04``) or unique fragment."""
    item = content.resolve(app, ref, "chapter")
    assert isinstance(item, Chapter)
    return item


def _lane(app: App) -> Sequence[tuple[int, Sequence[int] | None]]:
    configured = app.setting("lane")
    if isinstance(configured, list):
        lane = []
        for entry in configured:
            if isinstance(entry, (list, tuple)) and len(entry) == 2 and isinstance(entry[0], int):
                numbers = entry[1] if isinstance(entry[1], list) else None
                lane.append((entry[0], numbers))
        if lane:
            return lane
    return DEFAULT_LANE


def suggested_order(app: App) -> list[Chapter]:
    """Every written chapter exactly once, in the lane order; chapters of parts the lane does
    not mention follow at the end in part/number order."""
    content.ensure_index(app)
    chapters = [c for c in content.list_items(app, kind="chapter") if isinstance(c, Chapter)]
    ordered: list[Chapter] = []
    taken: set[str] = set()
    for part, numbers in _lane(app):
        for chapter in chapters:
            if chapter.part == part and chapter.id not in taken and (numbers is None or chapter.ordinal in numbers):
                ordered.append(chapter)
                taken.add(chapter.id)
    ordered.extend(c for c in chapters if c.id not in taken)
    return ordered


# --------------------------------------------------------------------------- reading status
def statuses(app: App) -> dict[str, str]:
    """``{chapter id: reading status}`` for chapters that have one recorded."""
    return {r["chapter_id"]: r["status"] for r in app.conn.execute("SELECT chapter_id, status FROM chapter_progress")}


def get_status(app: App, chapter_id: str) -> str:
    return statuses(app).get(chapter_id, "unread")


def set_status(app: App, chapter_id: str, status: str) -> dict[str, Any]:
    """Record the learner's reading status for a chapter."""
    if status not in READING_STATUSES:
        raise ValueError(f"status must be one of {', '.join(READING_STATUSES)}")
    now = app.now_iso()
    with db.transaction(app.conn) as conn:
        row = conn.execute("SELECT * FROM chapter_progress WHERE chapter_id = ?", (chapter_id,)).fetchone()
        started = row["started_at"] if row else None
        finished = row["finished_at"] if row else None
        if status in ("reading", "read") and started is None:
            started = now
        if status == "read":
            finished = finished or now
        elif status == "unread":
            started = finished = None
        else:
            finished = None
        conn.execute(
            "INSERT INTO chapter_progress (chapter_id, status, started_at, finished_at, updated_at) "
            "VALUES (?, ?, ?, ?, ?) ON CONFLICT(chapter_id) DO UPDATE SET status = excluded.status, "
            "started_at = excluded.started_at, finished_at = excluded.finished_at, updated_at = excluded.updated_at",
            (chapter_id, status, started, finished, now))
        if row is None or row["status"] != status:
            activity.log_event(app, "chapter_status", chapter_id, {"status": status})
    return db.query_one(app.conn, "SELECT * FROM chapter_progress WHERE chapter_id = ?", (chapter_id,)) or {}


def next_chapter(app: App, part: int | None = None) -> Chapter | None:
    """The chapter to read next: the first one in the suggested order that is being read,
    otherwise the first unread one. ``None`` when everything written has been read."""
    state = statuses(app)
    order = [c for c in suggested_order(app) if part is None or c.part == part]
    for wanted in ("reading", "unread"):
        for chapter in order:
            if state.get(chapter.id, "unread") == wanted:
                return chapter
    return None


def parts_overview(app: App) -> list[dict[str, Any]]:
    """Parts with every planned chapter: whether it is written yet and its reading status.

    A part's ``planned`` total comes from the table of contents, so progress is honest about
    chapters that do not exist yet.
    """
    content.ensure_index(app)
    state = statuses(app)
    written = {c.id: c for c in content.list_items(app, kind="chapter") if isinstance(c, Chapter)}
    overview = []
    for part in content.list_items(app, kind="part"):
        assert isinstance(part, Part)
        rows: list[dict[str, Any]] = []
        listed: set[str] = set()
        for entry in part.planned:
            chapter = written.get(entry["id"])
            listed.add(entry["id"])
            rows.append(_chapter_row(entry["id"], part.number, entry["number"], entry["title"], chapter, state))
        for chapter in written.values():       # written but missing from the table of contents
            if chapter.part == part.number and chapter.id not in listed:
                rows.append(_chapter_row(chapter.id, part.number, chapter.ordinal or 0, chapter.title, chapter, state))
        rows.sort(key=lambda r: r["number"])
        overview.append({
            "id": part.id, "number": part.number, "title": part.title, "dir": part.data.get("dir"),
            "planned": len(rows), "written": sum(r["written"] for r in rows),
            "read": sum(r["status"] == "read" for r in rows),
            "reading": sum(r["status"] == "reading" for r in rows), "chapters": rows})
    overview.sort(key=lambda p: p["number"])
    return overview


def _chapter_row(chapter_id: str, part: int, number: int, title: str, chapter: Chapter | None,
                 state: dict[str, str]) -> dict[str, Any]:
    return {"id": chapter_id, "label": f"{part}.{number:02d}", "number": number,
            "title": chapter.title if chapter else title, "written": chapter is not None,
            "status": state.get(chapter_id, "unread") if chapter else "unwritten",
            "path": chapter.path if chapter else None,
            "has_quiz": bool(chapter and chapter.quiz_id), "has_cards": bool(chapter and chapter.deck_id),
            "has_lab": bool(chapter and chapter.lab_path), "has_exercises": bool(chapter and chapter.exercises_path)}


# --------------------------------------------------------------------------- exercises
def list_exercises(app: App, chapter: Chapter) -> list[dict[str, Any]]:
    """The chapter's exercises as a checklist: ``key``, ``title``, ``done``.

    Exercises are recognised as headings in ``exercises.md`` that start with a number
    (``## 3. …``, ``### Exercise 3 — …``); the key is ``ex03``. If the file has no numbered
    headings, every level-2 heading is an item keyed by its position.
    """
    if not chapter.exercises_path:
        return []
    text, _problem = textutil.read_text(app.abspath(chapter.exercises_path))
    if text is None:
        return []
    heads = textutil.headings(textutil.split_front_matter(text)[1])
    found: list[tuple[str, str]] = []
    seen: set[str] = set()
    for level, title in heads:
        match = _EXERCISE_HEADING_RE.match(title)
        if level >= 2 and match:
            key = f"ex{int(match.group(1)):02d}"
            if key not in seen:
                seen.add(key)
                found.append((key, title))
    if not found:
        found = [(f"s{n:02d}", title) for n, (level, title) in
                 enumerate((h for h in heads if h[0] == 2), start=1)]
    done = {r["exercise_key"] for r in app.conn.execute(
        "SELECT exercise_key FROM exercise_progress WHERE chapter_id = ? AND done = 1", (chapter.id,))}
    return [{"key": key, "title": title, "done": key in done} for key, title in found]


def set_exercise(app: App, chapter: Chapter, key: str, done: bool = True) -> None:
    """Tick or untick one exercise of the checklist (self-reported)."""
    known = {e["key"] for e in list_exercises(app, chapter)}
    wanted = key.strip().lower()
    if wanted.isdigit():
        wanted = f"ex{int(wanted):02d}"
    if wanted not in known:
        raise NotFoundError(f"Chapter {chapter.id} has no exercise '{key}'. "
                            f"Known: {', '.join(sorted(known)) or 'none (no exercises.md yet)'}")
    with db.transaction(app.conn) as conn:
        conn.execute(
            "INSERT INTO exercise_progress (chapter_id, exercise_key, done, updated_at) VALUES (?, ?, ?, ?) "
            "ON CONFLICT(chapter_id, exercise_key) DO UPDATE SET done = excluded.done, updated_at = excluded.updated_at",
            (chapter.id, wanted, int(done), app.now_iso()))
        activity.log_event(app, "exercise", chapter.id, {"key": wanted, "done": bool(done)})
