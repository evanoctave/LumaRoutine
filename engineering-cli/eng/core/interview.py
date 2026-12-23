"""Interview practice: question lookup, self-graded practice history, mock sessions.

Practice is self-graded against the question's ``key_points``: after answering aloud (or in
writing) the learner ticks the key points they actually covered. The stored coverage is
``key_points_hit / key_points_total`` - a record of the learner's own judgement, kept separate
from automatically graded evidence and not used for chapter mastery.
"""
from __future__ import annotations

import json
from typing import Any, Mapping, Sequence

from . import activity, content, db, textutil
from .app import App
from .errors import ContentError, NotFoundError, StateError
from .quiz import seeded_shuffle


def load_question(app: App, question_id: str) -> dict[str, Any]:
    """The full question (model answer, key points, follow-ups …) read from its bank file."""
    content.ensure_index(app)
    row = app.conn.execute("SELECT path, bank_id, category FROM idx_iq WHERE id = ? ORDER BY path LIMIT 1",
                           (question_id,)).fetchone()
    if row is None:
        raise NotFoundError(f"No interview question with id '{question_id}'.")
    doc, problem = textutil.load_yaml_file(app.abspath(row["path"]))
    if problem or not isinstance(doc, dict):
        raise ContentError(f"{row['path']}: {problem or 'not a mapping'}")
    for question in doc.get("questions") or []:
        if isinstance(question, dict) and question.get("id") == question_id:
            full = textutil.jsonable(dict(question))
            full.setdefault("category", row["category"])
            full["bank_id"] = row["bank_id"]
            full["key_points"] = [str(k) for k in full.get("key_points") or []]
            return full
    raise NotFoundError(f"Question '{question_id}' is no longer in {row['path']}; run 'eng index'.")


def list_questions(app: App, category: str | None = None, level: str | None = None,
                   min_difficulty: int | None = None, max_difficulty: int | None = None,
                   bank_id: str | None = None) -> list[dict[str, Any]]:
    """Indexed questions with practice counts (``practised``, ``last_coverage_pct``)."""
    content.ensure_index(app)
    questions = content.interview_questions(app, category, level, min_difficulty, max_difficulty, bank_id)
    history: dict[str, dict[str, Any]] = {}
    for row in app.conn.execute("SELECT question_id, key_points_hit, key_points_total FROM interview_practice ORDER BY id"):
        entry = history.setdefault(row["question_id"], {"practised": 0, "last_coverage_pct": None})
        entry["practised"] += 1
        if row["key_points_total"]:
            entry["last_coverage_pct"] = round(100.0 * row["key_points_hit"] / row["key_points_total"], 1)
    for question in questions:
        question.update(history.get(question["id"], {"practised": 0, "last_coverage_pct": None}))
    return questions


def record_practice(app: App, question_id: str, hit_indexes: Sequence[int], self_grade: int | None = None,
                    seconds: int | None = None, note: str = "", session_id: int | None = None) -> dict[str, Any]:
    """Store one practice of a question.

    ``hit_indexes`` are the 0-based indices of the key points the learner judges they covered.
    ``self_grade`` (0-5) is optional overall self-assessment.
    """
    question = load_question(app, question_id)
    total = len(question["key_points"])
    hits = sorted({int(i) for i in hit_indexes})
    if any(i < 0 or i >= total for i in hits):
        raise ValueError(f"key point indices must be between 0 and {total - 1}")
    if self_grade is not None and not 0 <= int(self_grade) <= 5:
        raise ValueError("self_grade must be between 0 and 5")
    with db.transaction(app.conn) as conn:
        practice_id = db.insert(conn, "interview_practice", {
            "question_id": question_id, "bank_id": question.get("bank_id"), "category": question.get("category"),
            "ts": app.now_iso(), "day": app.today_iso(), "key_points_total": total, "key_points_hit": len(hits),
            "hit_indexes": json.dumps(hits), "self_grade": self_grade, "seconds": seconds,
            "note": note.strip(), "session_id": session_id})
        activity.log_event(app, "interview_practice", question_id, {"hit": len(hits), "of": total})
    return {"id": practice_id, "question_id": question_id, "key_points_hit": len(hits), "key_points_total": total,
            "coverage_pct": round(100.0 * len(hits) / total, 1) if total else None,
            "missed": [question["key_points"][i] for i in range(total) if i not in hits]}


def history(app: App, question_id: str | None = None, limit: int = 50) -> list[dict[str, Any]]:
    """Practice records, newest first."""
    if question_id:
        return db.query_all(app.conn, "SELECT * FROM interview_practice WHERE question_id = ? ORDER BY id DESC LIMIT ?",
                            (question_id, limit))
    return db.query_all(app.conn, "SELECT * FROM interview_practice ORDER BY id DESC LIMIT ?", (limit,))


def assemble_mock(app: App, mix: Mapping[str, int] | None = None, count: int = 6,
                  min_difficulty: int | None = None, max_difficulty: int | None = None,
                  level: str | None = None, seed: int | None = None,
                  time_limit_minutes: int | None = None) -> dict[str, Any]:
    """Create a mock-interview session.

    ``mix`` maps category -> number of questions (e.g. ``{"c-language": 2, "embedded": 3,
    "behavioral": 1}``); without it, ``count`` questions are spread evenly over the available
    categories. Within a category, questions practised least often come first; ties are broken
    by a shuffle that is reproducible for a given ``seed``. Returns the session with its ordered
    ``question_ids`` and a ``shortfall`` map for categories that had too few questions.
    """
    pool = list_questions(app, level=level, min_difficulty=min_difficulty, max_difficulty=max_difficulty)
    if not pool:
        raise NotFoundError("No interview questions match these filters (is the question bank indexed?).")
    by_category: dict[str, list[dict[str, Any]]] = {}
    for question in seeded_shuffle(pool, seed if seed is not None else 0):
        by_category.setdefault(question["category"] or "uncategorised", []).append(question)
    for questions in by_category.values():
        questions.sort(key=lambda q: q["practised"])   # stable: keeps the seeded order among ties
    if mix is None:
        mix = {}
        categories = sorted(by_category)
        for position in range(max(0, count)):
            category = categories[position % len(categories)]
            mix[category] = mix.get(category, 0) + 1
    chosen: list[str] = []
    shortfall: dict[str, int] = {}
    for category, wanted in mix.items():
        available = by_category.get(category, [])
        chosen.extend(q["id"] for q in available[:wanted])
        if len(available) < wanted:
            shortfall[category] = wanted - len(available)
    if not chosen:
        raise NotFoundError("None of the requested categories has questions: " + ", ".join(mix))
    spec = {"mix": dict(mix), "min_difficulty": min_difficulty, "max_difficulty": max_difficulty,
            "level": level, "seed": seed}
    with db.transaction(app.conn) as conn:
        session_id = db.insert(conn, "interview_sessions", {
            "started_at": app.now_iso(), "status": "in_progress", "time_limit_minutes": time_limit_minutes,
            "spec": json.dumps(spec, sort_keys=True), "question_ids": json.dumps(chosen)})
        activity.log_event(app, "interview_session_started", str(session_id), {"questions": len(chosen)})
    return {**session_detail(app, session_id), "shortfall": shortfall}


def session_detail(app: App, session_id: int) -> dict[str, Any]:
    """A session with its question ids and the practice records made in it."""
    row = db.query_one(app.conn, "SELECT * FROM interview_sessions WHERE id = ?", (session_id,))
    if row is None:
        raise NotFoundError(f"No mock-interview session with id {session_id}.")
    row["spec"] = json.loads(row["spec"] or "{}")
    row["question_ids"] = json.loads(row["question_ids"] or "[]")
    row["practice"] = db.query_all(app.conn, "SELECT * FROM interview_practice WHERE session_id = ? ORDER BY id",
                                   (session_id,))
    return row


def finish_session(app: App, session_id: int, abandoned: bool = False) -> dict[str, Any]:
    """Close a session and summarise it: questions answered, key-point coverage, time used."""
    session = session_detail(app, session_id)
    if session["status"] != "in_progress":
        raise StateError(f"Mock-interview session {session_id} is already {session['status']}.")
    db.update(app.conn, "interview_sessions", {"finished_at": app.now_iso(),
                                               "status": "abandoned" if abandoned else "finished"},
              "id = ?", (session_id,))
    session = session_detail(app, session_id)
    answered = {p["question_id"] for p in session["practice"]}
    hit = sum(p["key_points_hit"] for p in session["practice"])
    total = sum(p["key_points_total"] for p in session["practice"])
    from .app import parse_iso

    minutes = (parse_iso(session["finished_at"]) - parse_iso(session["started_at"])).total_seconds() / 60.0
    limit = session["time_limit_minutes"]
    session["summary"] = {
        "questions": len(session["question_ids"]), "answered": len(answered),
        "coverage_pct": round(100.0 * hit / total, 1) if total else None,
        "minutes": round(minutes, 1), "within_time": None if not limit else minutes <= limit}
    return session


def stats_by_category(app: App) -> list[dict[str, Any]]:
    """Per category: questions available, distinct questions practised, attempts, and the mean
    key-point coverage of the *latest* attempt of each practised question."""
    content.ensure_index(app)
    available: dict[str, int] = {}
    for question in content.interview_questions(app):
        key = question["category"] or "uncategorised"
        available[key] = available.get(key, 0) + 1
    latest: dict[str, dict[str, Any]] = {}
    attempts: dict[str, int] = {}
    for row in app.conn.execute("SELECT * FROM interview_practice ORDER BY id"):
        key = row["category"] or "uncategorised"
        attempts[key] = attempts.get(key, 0) + 1
        latest[row["question_id"]] = dict(row)
    result = []
    for category in sorted(set(available) | set(attempts)):
        rows = [r for r in latest.values() if (r["category"] or "uncategorised") == category and r["key_points_total"]]
        coverage = [r["key_points_hit"] / r["key_points_total"] for r in rows]
        result.append({"category": category, "questions": available.get(category, 0),
                       "practised": sum(1 for r in latest.values() if (r["category"] or "uncategorised") == category),
                       "attempts": attempts.get(category, 0),
                       "coverage_pct": round(100.0 * sum(coverage) / len(coverage), 1) if coverage else None})
    return result
