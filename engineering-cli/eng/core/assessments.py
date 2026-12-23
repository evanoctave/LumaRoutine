"""Assessments: timed attempts, automatic and rubric grading, pass/fail.

An attempt has a hard deadline fixed at start (``started_at + time_limit_minutes``). Parts are
graded one by one:

* ``quiz``      - graded automatically (:mod:`eng.core.quiz`).
* ``practical`` - laid out like a challenge; scored 100 when its tests pass *during the
  attempt* (a counting run, see :mod:`eng.core.challenges`), else 0.
* ``written`` / ``oral`` - the learner scores their own answer against the rubric; the record
  is flagged ``self_scored`` so nobody mistakes it for an automatic result.

The final score is the weight-averaged part score; a part that was never graded counts as 0.
An attempt **passes** only if the score reaches ``passing_score`` *and* it was finished before
the deadline. A late finish is recorded with its score and ``within_time = 0`` and does not
pass: exam conditions are part of what an assessment measures.
"""
from __future__ import annotations

import json
from datetime import timedelta
from typing import Any, Mapping, Sequence

from . import activity, challenges, content, db, quiz as quiz_mod
from .app import App, parse_iso, to_iso
from .content import Assessment
from .errors import ContentError, NotFoundError, StateError


def get_assessment(app: App, ref: str) -> Assessment:
    item = content.resolve(app, ref, "assessment")
    assert isinstance(item, Assessment)
    return item


def _attempt(app: App, attempt_id: int) -> dict[str, Any]:
    row = db.query_one(app.conn, "SELECT * FROM assessment_attempts WHERE id = ?", (attempt_id,))
    if row is None:
        raise NotFoundError(f"No assessment attempt with id {attempt_id}.")
    return row


def _open_attempt(app: App, attempt_id: int) -> dict[str, Any]:
    row = _attempt(app, attempt_id)
    if row["status"] != "in_progress":
        raise StateError(f"Assessment attempt {attempt_id} is already {row['status']}; start a new attempt.")
    return row


def current_attempt(app: App, assessment_id: str) -> dict[str, Any] | None:
    """The in-progress attempt of an assessment, if any."""
    return db.query_one(app.conn, "SELECT * FROM assessment_attempts WHERE assessment_id = ? "
                                  "AND status = 'in_progress' ORDER BY id DESC LIMIT 1", (assessment_id,))


def start_attempt(app: App, assessment: Assessment) -> dict[str, Any]:
    """Start the clock. Refuses while another attempt of the same assessment is in progress."""
    if assessment.time_limit_minutes <= 0 or not assessment.parts:
        raise ContentError(f"{assessment.id} is not usable (no parts or no time limit); see 'eng index'.")
    running = current_attempt(app, assessment.id)
    if running:
        raise StateError(f"Attempt {running['id']} of {assessment.id} is still in progress "
                         f"(deadline {running['deadline_at']}). Finish or abandon it first.")
    now = app.now()
    with db.transaction(app.conn) as conn:
        attempt_id = db.insert(conn, "assessment_attempts", {
            "assessment_id": assessment.id, "started_at": to_iso(now),
            "deadline_at": to_iso(now + timedelta(minutes=assessment.time_limit_minutes)),
            "status": "in_progress", "time_limit_minutes": assessment.time_limit_minutes,
            "passing_score": assessment.passing_score})
        activity.log_event(app, "assessment_started", assessment.id, {"attempt_id": attempt_id})
    return _attempt(app, attempt_id)


def seconds_remaining(app: App, attempt: Mapping[str, Any]) -> int:
    """Seconds until the deadline (negative once it has passed)."""
    return int((parse_iso(attempt["deadline_at"]) - app.now()).total_seconds())


def _part(assessment: Assessment, part_index: int, kinds: Sequence[str]) -> dict[str, Any]:
    parts = assessment.parts
    if not 0 <= part_index < len(parts):
        raise NotFoundError(f"{assessment.id} has parts 0..{len(parts) - 1}; there is no part {part_index}.")
    part = parts[part_index]
    if part["kind"] not in kinds:
        raise StateError(f"Part {part_index} of {assessment.id} is a '{part['kind']}' part, not {' or '.join(kinds)}.")
    return part


def _store_part(app: App, attempt_id: int, part_index: int, part: Mapping[str, Any], score_pct: float,
                detail: dict[str, Any]) -> dict[str, Any]:
    score = max(0.0, min(100.0, float(score_pct)))
    app.conn.execute(
        "INSERT OR REPLACE INTO assessment_parts (attempt_id, part_index, kind, weight, score_pct, detail, graded_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)",
        (attempt_id, part_index, part["kind"], part["weight"], score, json.dumps(detail, sort_keys=True), app.now_iso()))
    return {"attempt_id": attempt_id, "part_index": part_index, "kind": part["kind"], "weight": part["weight"],
            "score_pct": score, "detail": detail}


def load_part_quiz(app: App, assessment: Assessment, part_index: int) -> quiz_mod.Quiz:
    """The quiz of a ``quiz`` part, loaded from the assessment directory."""
    part = _part(assessment, part_index, ("quiz",))
    relative = f"{assessment.dir}/{part.get('file') or 'quiz.yaml'}"
    path = app.abspath(relative)
    if not path.is_file():
        raise ContentError(f"{assessment.id}: quiz file {relative} does not exist.")
    return quiz_mod.load_quiz_file(path, relative)


def grade_quiz_part(app: App, attempt_id: int, part_index: int, answers: Mapping[str, Any]) -> dict[str, Any]:
    """Grade the quiz part from ``{question id: parsed answer}`` (all questions, file order)."""
    attempt = _open_attempt(app, attempt_id)
    assessment = get_assessment(app, attempt["assessment_id"])
    loaded = load_part_quiz(app, assessment, part_index)
    with db.transaction(app.conn):
        result = quiz_mod.record_attempt(app, loaded, loaded.questions, answers, mode="assessment",
                                         started_at=attempt["started_at"], assessment_attempt_id=attempt_id)
        return _store_part(app, attempt_id, part_index, assessment.parts[part_index], result.score_pct,
                           {"quiz_attempt_id": result.attempt_id, "correct": result.correct, "total": result.total})


def practical_item(app: App, assessment: Assessment, part_index: int) -> content.Workable | None:
    """The challenge manifest inside a ``practical`` part's directory, if it has one."""
    part = _part(assessment, part_index, ("practical",))
    directory = f"{assessment.dir}/{part.get('dir') or 'practical'}".rstrip("/")
    for item in content.list_items(app, kind="challenge"):
        if item.dir == directory:
            assert isinstance(item, content.Workable)
            return item
    return None


def grade_practical_part(app: App, attempt_id: int, part_index: int) -> dict[str, Any]:
    """Run the practical part's tests now (starting its workspace if needed): 100 or 0."""
    attempt = _open_attempt(app, attempt_id)
    assessment = get_assessment(app, attempt["assessment_id"])
    item = practical_item(app, assessment, part_index)
    if item is None:
        raise ContentError(f"Part {part_index} of {assessment.id} has no challenge.yaml, so it cannot be tested "
                           "automatically; score it against the rubric with grade_rubric_part instead.")
    challenges.start(app, item)
    run = challenges.run_tests(app, item)
    counted = run.passed and not run.tampered
    return _store_part(app, attempt_id, part_index, assessment.parts[part_index], 100.0 if counted else 0.0,
                       {"item_id": item.id, "passed": run.passed, "exit_code": run.exit_code,
                        "tampered": list(run.tampered), "timed_out": run.timed_out})


def grade_rubric_part(app: App, attempt_id: int, part_index: int,
                      scores: Sequence[Mapping[str, Any]]) -> dict[str, Any]:
    """Record the learner's own rubric scores for a written/oral (or manifest-less practical) part.

    ``scores`` is a list of ``{"criterion": str, "points": number, "max_points": number}``;
    the part score is ``sum(points) / sum(max_points)``.
    """
    attempt = _open_attempt(app, attempt_id)
    assessment = get_assessment(app, attempt["assessment_id"])
    part = _part(assessment, part_index, ("written", "oral", "practical"))
    cleaned = []
    for entry in scores:
        points, maximum = float(entry["points"]), float(entry["max_points"])
        if maximum <= 0 or not 0 <= points <= maximum:
            raise ValueError(f"rubric score for '{entry.get('criterion')}' must satisfy 0 <= points <= max_points")
        cleaned.append({"criterion": str(entry.get("criterion", "")), "points": points, "max_points": maximum})
    if not cleaned:
        raise ValueError("at least one rubric score is required")
    total, maximum = sum(c["points"] for c in cleaned), sum(c["max_points"] for c in cleaned)
    return _store_part(app, attempt_id, part_index, part, 100.0 * total / maximum,
                       {"self_scored": True, "scores": cleaned, "rubric": part.get("rubric")})


def finish_attempt(app: App, attempt_id: int) -> dict[str, Any]:
    """Stop the clock, compute the weighted score and pass/fail (see module docstring)."""
    attempt = _open_attempt(app, attempt_id)
    assessment = content.get_item(app, attempt["assessment_id"])
    graded = {r["part_index"]: r for r in db.query_all(
        app.conn, "SELECT * FROM assessment_parts WHERE attempt_id = ?", (attempt_id,))}
    if isinstance(assessment, Assessment) and assessment.parts:
        weights = [(i, p["weight"]) for i, p in enumerate(assessment.parts)]
    else:   # the assessment vanished from the content: fall back to what was graded
        weights = [(i, r["weight"]) for i, r in graded.items()]
    total_weight = sum(w for _i, w in weights)
    earned = sum(w * graded[i]["score_pct"] for i, w in weights if i in graded)
    score = round(earned / total_weight, 2) if total_weight > 0 else 0.0
    now = app.now()
    within_time = now <= parse_iso(attempt["deadline_at"])
    passed = within_time and score >= attempt["passing_score"]
    with db.transaction(app.conn) as conn:
        db.update(conn, "assessment_attempts", {"finished_at": to_iso(now), "status": "finished", "score": score,
                                                "within_time": int(within_time), "passed": int(passed)},
                  "id = ?", (attempt_id,))
        activity.log_event(app, "assessment_finished", attempt["assessment_id"],
                           {"attempt_id": attempt_id, "score": score, "passed": passed, "within_time": within_time})
    return attempt_detail(app, attempt_id)


def abandon_attempt(app: App, attempt_id: int) -> dict[str, Any]:
    """Mark an in-progress attempt abandoned (it stays in the history, without a score)."""
    _open_attempt(app, attempt_id)
    db.update(app.conn, "assessment_attempts", {"status": "abandoned", "finished_at": app.now_iso()},
              "id = ?", (attempt_id,))
    return _attempt(app, attempt_id)


def attempt_detail(app: App, attempt_id: int) -> dict[str, Any]:
    """An attempt with its graded parts (``detail`` decoded)."""
    attempt = _attempt(app, attempt_id)
    parts = db.query_all(app.conn, "SELECT * FROM assessment_parts WHERE attempt_id = ? ORDER BY part_index",
                         (attempt_id,))
    for part in parts:
        part["detail"] = json.loads(part["detail"] or "{}")
    attempt["parts"] = parts
    return attempt


def attempts(app: App, assessment_id: str | None = None) -> list[dict[str, Any]]:
    """Attempts, newest first."""
    if assessment_id:
        return db.query_all(app.conn, "SELECT * FROM assessment_attempts WHERE assessment_id = ? ORDER BY id DESC",
                            (assessment_id,))
    return db.query_all(app.conn, "SELECT * FROM assessment_attempts ORDER BY id DESC")


def passed_assessment_ids(app: App) -> set[str]:
    """Assessments with at least one attempt that passed within the time limit."""
    return {r["assessment_id"] for r in app.conn.execute(
        "SELECT DISTINCT assessment_id FROM assessment_attempts WHERE status = 'finished' AND passed = 1")}
