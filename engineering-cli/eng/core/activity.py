"""The study log and what is derived from it (streaks, per-day activity).

Every recorded action appends one row to ``events``. Nothing is ever inferred from time spent
looking at a page: an event exists only because the learner *did* something that left a
record (answered a quiz, graded a card, ran a test, marked a chapter).
"""
from __future__ import annotations

import json
from dataclasses import dataclass
from datetime import date, timedelta
from typing import Any

from . import db
from .app import App

#: Event kinds that count as a day of study for the streak. Administrative events
#: (backup, import, starting a workspace) deliberately do not.
STREAK_KINDS = frozenset({
    "quiz_attempt", "review", "test_run", "lab_done", "exercise", "chapter_status",
    "assessment_finished", "interview_practice",
})


def log_event(app: App, kind: str, ref_id: str | None = None,
              detail: dict[str, Any] | None = None) -> int:
    """Append an event dated now and return its id."""
    return db.insert(app.conn, "events", {
        "ts": app.now_iso(), "day": app.today_iso(), "kind": kind, "ref_id": ref_id,
        "detail": json.dumps(detail or {}, sort_keys=True),
    })


def recent(app: App, limit: int = 30, kind: str | None = None) -> list[dict[str, Any]]:
    """Newest events first, ``detail`` decoded."""
    sql = "SELECT id, ts, day, kind, ref_id, detail FROM events"
    params: list[Any] = []
    if kind:
        sql += " WHERE kind = ?"
        params.append(kind)
    rows = db.query_all(app.conn, sql + " ORDER BY id DESC LIMIT ?", (*params, limit))
    for row in rows:
        row["detail"] = json.loads(row["detail"] or "{}")
    return rows


def study_days(app: App) -> list[date]:
    """Distinct local days with at least one streak-relevant event, oldest first."""
    marks = ", ".join("?" for _ in STREAK_KINDS)
    rows = app.conn.execute(f"SELECT DISTINCT day FROM events WHERE kind IN ({marks}) ORDER BY day",
                            tuple(sorted(STREAK_KINDS))).fetchall()
    return [date.fromisoformat(r["day"]) for r in rows]


@dataclass(frozen=True)
class Streak:
    """``current`` counts consecutive study days ending today, or ending yesterday when today
    has no study event yet (the streak is alive but not yet extended: ``studied_today`` False)."""

    current: int
    longest: int
    studied_today: bool
    last_day: str | None
    total_days: int

    def to_dict(self) -> dict[str, Any]:
        return {"current": self.current, "longest": self.longest, "studied_today": self.studied_today,
                "last_day": self.last_day, "total_days": self.total_days}


def compute_streak(days: list[date], today: date) -> Streak:
    """Pure streak computation over a sorted list of distinct study days."""
    if not days:
        return Streak(0, 0, False, None, 0)
    longest = run = 1
    for previous, current in zip(days, days[1:]):
        run = run + 1 if current - previous == timedelta(days=1) else 1
        longest = max(longest, run)
    day_set = set(days)
    studied_today = today in day_set
    cursor = today if studied_today else today - timedelta(days=1)
    current_run = 0
    while cursor in day_set:
        current_run += 1
        cursor -= timedelta(days=1)
    return Streak(current_run, longest, studied_today, days[-1].isoformat(), len(days))


def streak(app: App) -> Streak:
    return compute_streak(study_days(app), app.today())


def daily_activity(app: App, days: int = 14) -> list[dict[str, Any]]:
    """Per-day event counts for the last ``days`` days (including days with none), oldest first."""
    today = app.today()
    first = today - timedelta(days=days - 1)
    rows = app.conn.execute("SELECT day, kind, COUNT(*) AS n FROM events WHERE day >= ? GROUP BY day, kind",
                            (first.isoformat(),)).fetchall()
    by_day: dict[str, dict[str, int]] = {}
    for row in rows:
        by_day.setdefault(row["day"], {})[row["kind"]] = row["n"]
    result = []
    for offset in range(days):
        day = (first + timedelta(days=offset)).isoformat()
        kinds = by_day.get(day, {})
        result.append({"day": day, "events": sum(kinds.values()), "by_kind": kinds,
                       "studied": any(k in STREAK_KINDS for k in kinds)})
    return result
