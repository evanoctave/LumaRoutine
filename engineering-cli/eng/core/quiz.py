"""Quizzes: load, order, grade and record attempts.

The engine is split so that the terminal (``eng quiz``), the web app and assessments share it:
:func:`load_quiz` -> :func:`select_questions` -> the caller collects answers however it likes
-> :func:`record_attempt` grades (via :mod:`eng.core.grading`) and stores everything.

An attempt only counts as *passing the quiz* when it is a ``full`` attempt: every valid
question of the file was presented and answered, and the score reached the pass mark. A
subset or a retry of the wrong questions is practice - it is recorded, but it is not evidence
that the whole chapter quiz can be passed.
"""
from __future__ import annotations

import json
import random
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Mapping, Sequence

from . import activity, content, db, textutil
from .app import App
from .errors import ContentError, NotFoundError
from .grading import grade_answer, question_problem

MODES = ("full", "subset", "retry-wrong", "assessment")


@dataclass
class Quiz:
    """A loaded quiz. ``questions`` holds only valid questions; ``problems`` says what was dropped."""

    id: str
    title: str
    source: str | None
    path: str
    questions: list[dict[str, Any]] = field(default_factory=list)
    problems: list[str] = field(default_factory=list)

    def question(self, question_id: str) -> dict[str, Any] | None:
        return next((q for q in self.questions if q["id"] == question_id), None)


@dataclass(frozen=True)
class AttemptResult:
    attempt_id: int
    quiz_id: str
    mode: str
    total: int          # questions presented
    answered: int
    correct: int
    score_pct: float    # correct / total; unanswered questions count as wrong
    complete: bool      # full attempt with every question answered
    passed: bool        # complete and score_pct >= pass mark
    results: list[dict[str, Any]]   # per question: question_id, given, correct

    def to_dict(self) -> dict[str, Any]:
        return {"attempt_id": self.attempt_id, "quiz_id": self.quiz_id, "mode": self.mode,
                "total": self.total, "answered": self.answered, "correct": self.correct,
                "score_pct": self.score_pct, "complete": self.complete, "passed": self.passed,
                "results": self.results}


def load_quiz_file(path: Path, shown_path: str | None = None) -> Quiz:
    """Load and validate a ``quiz.yaml``. Invalid questions are dropped and listed in
    ``Quiz.problems``; an unusable file raises :class:`ContentError`."""
    shown = shown_path or str(path)
    doc, problem = textutil.load_yaml_file(path)
    if problem or not isinstance(doc, dict):
        raise ContentError(f"{shown}: {problem or 'quiz file must be a YAML mapping'}. "
                           "Fix the file (python3 scripts/validate_content.py shows the details).")
    quiz = Quiz(id=str(doc.get("quiz_id") or Path(shown).stem), title=str(doc.get("title") or doc.get("quiz_id") or shown),
                source=doc.get("source") if isinstance(doc.get("source"), str) else None, path=shown)
    seen: set[str] = set()
    for number, question in enumerate(doc.get("questions") if isinstance(doc.get("questions"), list) else [], start=1):
        why = question_problem(question)
        if why is None and question["id"] in seen:
            why = f"duplicate question id {question['id']!r}"
        if why:
            quiz.problems.append(f"question #{number}: {why}")
            continue
        seen.add(question["id"])
        quiz.questions.append(textutil.jsonable(dict(question)))
    if not quiz.questions:
        raise ContentError(f"{shown}: the quiz has no usable questions.")
    return quiz


def find_quiz(app: App, ref: str) -> content.Item:
    """Resolve a quiz id, a chapter id or a chapter shorthand (``4.04``) to the quiz item."""
    content.ensure_index(app)
    exact = content.get_item(app, ref)
    if exact is not None and exact.kind == "quiz":
        return exact
    try:
        owner = exact if exact is not None and exact.kind == "chapter" else content.resolve(app, ref, "chapter")
    except NotFoundError:
        return content.resolve(app, ref, "quiz")
    quiz_id = owner.data.get("quiz_id")
    item = content.get_item(app, quiz_id) if quiz_id else None
    if item is None:
        raise NotFoundError(f"Chapter {owner.id} has no quiz.yaml yet (the chapter may still be in progress).")
    return item


def load_quiz(app: App, ref: str) -> Quiz:
    """Load the quiz for a quiz id or chapter reference, straight from the file."""
    item = find_quiz(app, ref)
    quiz = load_quiz_file(app.abspath(item.path), item.path)
    quiz.id = item.id
    quiz.source = item.source or quiz.source
    return quiz


def seeded_shuffle(items: Sequence[Any], seed: int) -> list[Any]:
    """Fisher-Yates driven by ``random.Random(seed).random()``.

    Python guarantees that ``random()`` reproduces the same sequence for a seed across
    versions; it does not guarantee that for ``shuffle()``. A seed printed in 2027 must give
    the same question order in 2032.
    """
    rng = random.Random(seed)
    result = list(items)
    for i in range(len(result) - 1, 0, -1):
        j = int(rng.random() * (i + 1))
        result[i], result[j] = result[j], result[i]
    return result


def select_questions(quiz: Quiz, count: int | None = None, seed: int | None = None,
                     only_ids: Sequence[str] | None = None) -> list[dict[str, Any]]:
    """Questions to present: file order, or a reproducible shuffle when ``seed`` is given;
    optionally restricted to ``only_ids`` and truncated to ``count``."""
    questions = list(quiz.questions)
    if only_ids is not None:
        wanted = set(only_ids)
        questions = [q for q in questions if q["id"] in wanted]
    if seed is not None:
        questions = seeded_shuffle(questions, seed)
    if count is not None:
        questions = questions[:max(0, count)]
    return questions


def public_question(question: Mapping[str, Any]) -> dict[str, Any]:
    """A question without its answer and explanation - what may be sent to a browser before
    the learner has answered."""
    return {k: v for k, v in question.items() if k not in ("answer", "explanation", "tolerance")}


def wrong_question_ids(app: App, quiz_id: str) -> list[str]:
    """Ids of questions whose *most recent* recorded answer was wrong or skipped."""
    rows = app.conn.execute(
        "SELECT a.question_id, a.correct FROM quiz_answers a JOIN quiz_attempts t ON t.id = a.attempt_id "
        "WHERE t.quiz_id = ? ORDER BY t.id, a.position", (quiz_id,)).fetchall()
    latest: dict[str, int] = {}
    for row in rows:
        latest[row["question_id"]] = row["correct"]
    return [question_id for question_id, correct in latest.items() if not correct]


def pass_mark(app: App) -> float:
    try:
        return float(app.setting("quiz_pass_percent"))
    except (TypeError, ValueError):
        return 80.0


def record_attempt(app: App, quiz: Quiz, questions: Sequence[Mapping[str, Any]],
                   answers: Mapping[str, Any], mode: str = "full", seed: int | None = None,
                   started_at: str | None = None, assessment_attempt_id: int | None = None) -> AttemptResult:
    """Grade ``answers`` (``{question id: parsed answer or None}``) for the presented
    ``questions`` and store the attempt with one row per question.

    ``mode='full'`` is downgraded to ``'subset'`` when not every question of the quiz was
    presented, so a partial run can never be mistaken for a pass of the whole quiz.
    """
    if mode not in MODES:
        raise ValueError(f"mode must be one of {MODES}")
    presented = list(questions)
    if mode == "full" and {q["id"] for q in presented} != {q["id"] for q in quiz.questions}:
        mode = "subset"
    results = []
    for question in presented:
        given = answers.get(question["id"])
        results.append({"question_id": question["id"], "given": given,
                        "answered": given is not None, "correct": grade_answer(question, given)})
    total = len(results)
    answered = sum(r["answered"] for r in results)
    correct = sum(r["correct"] for r in results)
    score = round(100.0 * correct / total, 2) if total else 0.0
    now = app.now_iso()
    with db.transaction(app.conn) as conn:
        attempt_id = db.insert(conn, "quiz_attempts", {
            "quiz_id": quiz.id, "source_id": quiz.source, "mode": mode, "seed": seed,
            "started_at": started_at or now, "finished_at": now, "day": app.today_iso(),
            "quiz_size": len(quiz.questions), "total": total, "answered": answered,
            "correct": correct, "score_pct": score, "assessment_attempt_id": assessment_attempt_id})
        conn.executemany(
            "INSERT INTO quiz_answers (attempt_id, position, question_id, given, correct) VALUES (?, ?, ?, ?, ?)",
            [(attempt_id, position, r["question_id"],
              None if r["given"] is None else json.dumps(r["given"]), int(r["correct"]))
             for position, r in enumerate(results)])
        activity.log_event(app, "quiz_attempt", quiz.id, {"mode": mode, "score_pct": score,
                                                          "correct": correct, "total": total})
    complete = mode in ("full", "assessment") and answered == total and total == len(quiz.questions)
    return AttemptResult(attempt_id, quiz.id, mode, total, answered, correct, score, complete,
                         complete and score >= pass_mark(app), results)


def attempts(app: App, quiz_id: str | None = None, source_id: str | None = None,
             limit: int = 50) -> list[dict[str, Any]]:
    """Recorded attempts, newest first, each with ``complete`` and ``passed`` computed."""
    where, params = ["1 = 1"], []
    if quiz_id:
        where.append("quiz_id = ?")
        params.append(quiz_id)
    if source_id:
        where.append("source_id = ?")
        params.append(source_id)
    rows = db.query_all(app.conn, f"SELECT * FROM quiz_attempts WHERE {' AND '.join(where)} "
                                  "ORDER BY id DESC LIMIT ?", (*params, limit))
    mark = pass_mark(app)
    for row in rows:
        row["complete"] = is_complete(row)
        row["passed"] = row["complete"] and row["score_pct"] >= mark
    return rows


def is_complete(attempt: Mapping[str, Any]) -> bool:
    """True for an attempt that covered and answered the whole quiz (see module docstring)."""
    return (attempt["mode"] in ("full", "assessment") and attempt["answered"] == attempt["total"]
            and attempt["total"] == attempt["quiz_size"] and attempt["total"] > 0)


def attempt_answers(app: App, attempt_id: int) -> list[dict[str, Any]]:
    """Per-question rows of one attempt (``given`` decoded from JSON)."""
    rows = db.query_all(app.conn, "SELECT position, question_id, given, correct FROM quiz_answers "
                                  "WHERE attempt_id = ? ORDER BY position", (attempt_id,))
    for row in rows:
        row["given"] = None if row["given"] is None else json.loads(row["given"])
        row["correct"] = bool(row["correct"])
    return rows
