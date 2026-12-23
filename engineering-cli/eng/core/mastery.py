"""Evidence-based mastery per chapter and per domain, weakest areas, and what to do next.

The 0-4 scale (levels are cumulative: level N requires every level below it):

===== ==================================================================================
0     no evidence
1     **quiz passed** - a complete attempt at the chapter quiz at or above the pass mark
2     **retained** - at least 80 % of the chapter's flashcards are currently retained, or the
      quiz was passed again, completely, at least 21 days after the first pass
3     **applied** - related challenges / labs passed (two, or one when only one exists)
4     **assessed** - a non-diagnostic assessment covering the chapter's domain was passed in
      time, on the strength of its automatically graded parts alone
===== ==================================================================================

What is deliberately *not* evidence: reading status, ticked exercises, time logged, interview
self-grades. Exact rules and the reasons are in docs/DATA_MODEL.md ("Mastery rules"); change
both together.
"""
from __future__ import annotations

import json
from dataclasses import dataclass, field
from datetime import date, timedelta
from typing import Any

from . import assessments, challenges, chapters, content, labs, quiz, srs
from .app import App
from .content import Assessment, Challenge, Chapter, Lab

LEVEL_NAMES = ("no evidence", "quiz passed", "retained", "applied", "assessed")
RETAINED_SHARE = 0.8
REPASS_DAYS = 21
APPLIED_REQUIRED = 2
#: A domain has level L when this share of its written chapters is at level L or higher.
DOMAIN_SHARE = 0.8


@dataclass(frozen=True)
class ChapterMastery:
    """Mastery of one chapter and every fact it was computed from."""

    chapter_id: str
    title: str
    label: str
    part: int | None
    domain: str | None
    level: int
    evidence: dict[str, Any] = field(default_factory=dict)
    next_step: str = ""

    def to_dict(self) -> dict[str, Any]:
        return {"chapter_id": self.chapter_id, "title": self.title, "label": self.label, "part": self.part,
                "domain": self.domain, "level": self.level, "level_name": LEVEL_NAMES[self.level],
                "evidence": self.evidence, "next_step": self.next_step}


# --------------------------------------------------------------------------- pure rules
def chapter_level(quiz_passed: bool, retained: bool, applied: bool, assessed: bool) -> int:
    """Cumulative level: the first missing kind of evidence stops the count."""
    level = 0
    for reached in (quiz_passed, retained, applied, assessed):
        if not reached:
            break
        level += 1
    return level


def recall_is_current(last_reviewed: date | None, interval: int, today: date) -> bool:
    """A retained card stops counting once it is overdue by more than its own interval:
    after that long without a review nothing is known about the memory any more."""
    return last_reviewed is not None and today <= last_reviewed + timedelta(days=2 * interval)


def applied_ok(passed_automated: int, passed_self_reported: int, linked_automated: int, linked: int) -> bool:
    """Enough applied work? Self-reported bench labs count, but never on their own when the
    chapter also has work that can be checked automatically."""
    passed = passed_automated + passed_self_reported
    if linked == 0 or passed < min(APPLIED_REQUIRED, linked):
        return False
    return passed_automated > 0 or linked_automated == 0


def domain_level(levels: list[int]) -> int:
    """Highest L such that at least 80 % of the chapters are at L or above."""
    if not levels:
        return 0
    return max(want for want in range(5)
               if sum(level >= want for level in levels) >= DOMAIN_SHARE * len(levels))


# --------------------------------------------------------------------------- evidence
def _quiz_evidence(app: App) -> dict[str, dict[str, Any]]:
    """Per quiz id: attempts, best/last score and the days of complete passing attempts."""
    result: dict[str, dict[str, Any]] = {}
    mark = quiz.pass_mark(app)
    for row in app.conn.execute("SELECT * FROM quiz_attempts ORDER BY id"):
        entry = result.setdefault(row["quiz_id"], {"attempts": 0, "best_pct": None, "last_pct": None, "pass_days": []})
        entry["attempts"] += 1
        if quiz.is_complete(row):
            entry["last_pct"] = row["score_pct"]
            entry["best_pct"] = max(entry["best_pct"] or 0.0, row["score_pct"])
            if row["score_pct"] >= mark:
                entry["pass_days"].append(row["day"])
    return result


def _recall_evidence(app: App) -> dict[str, dict[str, int]]:
    """Per deck id: introduced, currently retained and lapse counts (cards still in the content)."""
    today = app.today()
    result: dict[str, dict[str, int]] = {}
    for row in app.conn.execute(
            "SELECT s.* FROM srs_cards s JOIN idx_items i ON i.id = s.deck_id "
            "JOIN idx_cards c ON c.deck_id = s.deck_id AND c.card_id = s.card_id AND c.path = i.path"):
        entry = result.setdefault(row["deck_id"], {"introduced": 0, "retained": 0, "lapses": 0})
        entry["introduced"] += 1
        entry["lapses"] += row["lapses"]
        last = date.fromisoformat(row["last_reviewed_day"]) if row["last_reviewed_day"] else None
        if srs.is_retained(row["repetitions"], row["interval_days"]) \
                and recall_is_current(last, row["interval_days"], today):
            entry["retained"] += 1
    return result


def _challenge_counts(app: App, item: Challenge, row: dict[str, Any] | None) -> bool:
    """Solved, and not by reading every hint: the last hint is nearly the answer."""
    if row is None or row["status"] != "solved":
        return False
    used = row["hints_at_solve"] or 0
    return used == 0 or used < len(challenges.load_hints(app, item))


def _applied_evidence(app: App) -> dict[str, dict[str, list[str]]]:
    """Per chapter id: linked and passed applied work, split into automated / self-reported."""
    result: dict[str, dict[str, list[str]]] = {}

    def add(chapter_id: str, item_id: str, automated: bool, passed: bool) -> None:
        entry = result.setdefault(chapter_id, {"linked": [], "linked_automated": [], "passed_automated": [],
                                               "passed_self_reported": []})
        entry["linked"].append(item_id)
        if automated:
            entry["linked_automated"].append(item_id)
        if passed:
            entry["passed_automated" if automated else "passed_self_reported"].append(item_id)

    rows = challenges.all_statuses(app)
    for item in content.list_items(app, kind="challenge"):
        assert isinstance(item, Challenge)
        if item.data.get("origin") == "assessments" or not item.test_command:
            continue
        passed = _challenge_counts(app, item, rows.get(item.id))
        for chapter_id in dict.fromkeys(item.skills):
            add(chapter_id, item.id, True, passed)
    for lab in content.list_items(app, kind="lab"):
        assert isinstance(lab, Lab)
        passed = labs.counts_as_evidence(app, lab)
        for chapter_id in dict.fromkeys(lab.prerequisites):
            add(chapter_id, lab.id, bool(lab.test_command), passed)
    return result


def certifying_assessments(app: App) -> dict[str, list[str]]:
    """``{domain: [assessment ids]}`` for assessments that count for level 4.

    The attempt must have passed in time, the assessment must not be a diagnostic (those place a
    learner, they do not certify), and the automatically graded parts alone must reach the
    passing score - a self-scored essay can complete a pass but not carry it.
    """
    result: dict[str, list[str]] = {}
    for attempt_row in assessments.attempts(app):
        if attempt_row["status"] != "finished" or not attempt_row["passed"]:
            continue
        item = content.get_item(app, attempt_row["assessment_id"])
        if not isinstance(item, Assessment) or item.data.get("level") == "diagnostic":
            continue
        weight = earned = 0.0
        for part in app.conn.execute("SELECT * FROM assessment_parts WHERE attempt_id = ?", (attempt_row["id"],)):
            if not json.loads(part["detail"] or "{}").get("self_scored"):
                weight += part["weight"]
                earned += part["weight"] * part["score_pct"]
        if weight > 0 and earned / weight >= attempt_row["passing_score"]:
            for domain in item.domains:
                if item.id not in result.setdefault(domain, []):
                    result[domain].append(item.id)
    return result


def _next_step(chapter: Chapter, level: int, recall: dict[str, Any], applied: dict[str, Any]) -> str:
    if level == 0:
        return f"Pass the chapter quiz: eng quiz {chapter.id}" if chapter.quiz_id else "This chapter has no quiz yet."
    if level == 1:
        if chapter.deck_id:
            return (f"Retain the flashcards ({recall['retained']} of {recall['cards']} retained): "
                    f"eng review --deck {chapter.id}")
        return f"Pass the quiz again {REPASS_DAYS} days after the first pass: eng quiz {chapter.id}"
    if level == 2:
        remaining = [i for i in applied["linked"] if i not in applied["passed"]]
        return f"Apply it: {', '.join(remaining[:3])}" if remaining else "No challenge or lab is linked to this chapter yet."
    if level == 3:
        return f"Pass a timed assessment covering the domain '{chapter.domain}'."
    return "Keep reviewing; retention is what keeps this level."


def chapter_mastery(app: App) -> list[ChapterMastery]:
    """Mastery of every written chapter, in the suggested reading order."""
    content.ensure_index(app)
    quizzes, recalls = _quiz_evidence(app), _recall_evidence(app)
    applied_by_chapter, certified = _applied_evidence(app), certifying_assessments(app)
    deck_sizes = {d.id: int(d.data.get("n_cards") or 0) for d in content.list_items(app, kind="deck")}
    result = []
    for chapter in chapters.suggested_order(app):
        q = quizzes.get(chapter.quiz_id or "", {"attempts": 0, "best_pct": None, "last_pct": None, "pass_days": []})
        days = q["pass_days"]
        repassed = bool(days) and (date.fromisoformat(max(days)) - date.fromisoformat(min(days))).days >= REPASS_DAYS
        cards = deck_sizes.get(chapter.deck_id or "", 0)
        r = recalls.get(chapter.deck_id or "", {"introduced": 0, "retained": 0, "lapses": 0})
        by_cards = cards > 0 and r["retained"] >= RETAINED_SHARE * cards
        a = applied_by_chapter.get(chapter.id, {"linked": [], "linked_automated": [], "passed_automated": [],
                                                "passed_self_reported": []})
        applied = applied_ok(len(a["passed_automated"]), len(a["passed_self_reported"]),
                             len(a["linked_automated"]), len(a["linked"]))
        assessed = certified.get(chapter.domain or "", [])
        level = chapter_level(bool(days), by_cards or repassed, applied, bool(assessed))
        evidence = {
            "quiz": {"passed": bool(days), "attempts": q["attempts"], "best_pct": q["best_pct"],
                     "last_pct": q["last_pct"], "first_pass": min(days) if days else None},
            "recall": {"ok": by_cards or repassed, "cards": cards, "introduced": r["introduced"],
                       "retained": r["retained"], "lapses": r["lapses"], "quiz_passed_again": repassed},
            "applied": {"ok": applied, "linked": a["linked"],
                        "passed": a["passed_automated"] + a["passed_self_reported"],
                        "self_reported": a["passed_self_reported"]},
            "assessed": {"ok": bool(assessed), "assessments": assessed}}
        result.append(ChapterMastery(chapter.id, chapter.title, chapter.label, chapter.part, chapter.domain, level,
                                     evidence, _next_step(chapter, level, evidence["recall"], evidence["applied"])))
    return result


def domain_mastery(app: App, chapter_rows: list[ChapterMastery] | None = None) -> list[dict[str, Any]]:
    """Per domain: conservative ``level``, ``mean`` level, and the distribution over 0-4.
    Only *written* chapters count, so a domain's level can drop when new chapters appear."""
    rows = chapter_mastery(app) if chapter_rows is None else chapter_rows
    by_domain: dict[str, list[int]] = {}
    for row in rows:
        by_domain.setdefault(row.domain or "unspecified", []).append(row.level)
    return [{"domain": domain, "level": domain_level(levels), "level_name": LEVEL_NAMES[domain_level(levels)],
             "mean": round(sum(levels) / len(levels), 2), "chapters": len(levels),
             "with_evidence": sum(level > 0 for level in levels),
             "distribution": [levels.count(n) for n in range(5)]}
            for domain, levels in sorted(by_domain.items())]


# --------------------------------------------------------------------------- guidance
def weakest_areas(app: App, limit: int = 5, chapter_rows: list[ChapterMastery] | None = None) -> list[dict[str, Any]]:
    """Chapters the learner has *worked on* with the least evidence, weakest first.

    Untouched chapters are not "weak", they are simply next in the reading order. Order: level,
    then last complete quiz score, then share of cards retained, then lapses.
    """
    rows = chapter_mastery(app) if chapter_rows is None else chapter_rows
    reading = chapters.statuses(app)
    touched = []
    for row in rows:
        q, r = row.evidence["quiz"], row.evidence["recall"]
        if row.level >= 4 or not (q["attempts"] or r["introduced"] or row.evidence["applied"]["passed"]
                                  or reading.get(row.chapter_id) in ("reading", "read")):
            continue
        if q["last_pct"] is not None and not q["passed"]:
            reason = f"last quiz score {q['last_pct']:.0f} %"
        elif not q["passed"]:
            reason = "quiz not passed yet"
        elif r["lapses"]:
            reason = f"{r['lapses']} flashcard lapse(s)"
        else:
            reason = f"level {row.level}: {LEVEL_NAMES[row.level]}"
        share = r["retained"] / r["cards"] if r["cards"] else 0.0
        touched.append(((row.level, q["last_pct"] if q["last_pct"] is not None else 50.0, share, -r["lapses"]),
                        {"chapter_id": row.chapter_id, "title": row.title, "label": row.label, "domain": row.domain,
                         "level": row.level, "reason": reason, "next_step": row.next_step}))
    touched.sort(key=lambda pair: pair[0])
    return [entry for _key, entry in touched[:limit]]


def _action(kind: str, ref: str | None, title: str, reason: str, command: str) -> dict[str, Any]:
    return {"kind": kind, "ref": ref, "title": title, "reason": reason, "command": command}


def _chapter_action(app: App, rows: list[ChapterMastery]) -> dict[str, Any] | None:
    """The first unfinished chapter: one being read, else the first in the suggested order that
    is unread or whose quiz is not passed. Finished = marked read and quiz passed (if any)."""
    reading = chapters.statuses(app)
    has_quiz = {c.id: bool(c.quiz_id) for c in chapters.suggested_order(app)}
    unfinished = [r for r in rows if reading.get(r.chapter_id, "unread") != "read"
                  or (has_quiz.get(r.chapter_id) and not r.evidence["quiz"]["passed"])]
    if not unfinished:
        return None
    row = next((r for r in unfinished if reading.get(r.chapter_id) == "reading"), unfinished[0])
    status = reading.get(row.chapter_id, "unread")
    title = f"{row.label} {row.title}"
    if status == "read":
        return _action("quiz", row.chapter_id, title, "read, but its quiz is not passed yet", f"eng quiz {row.chapter_id}")
    reason = "you are reading it" if status == "reading" else "next unfinished chapter in the suggested order"
    return _action("chapter", row.chapter_id, title, reason, f"eng learn show {row.chapter_id}")


def _challenge_action(app: App, weak: list[dict[str, Any]]) -> dict[str, Any] | None:
    """An unsolved, runnable challenge that exercises the weakest worked-on chapters."""
    rank = {entry["chapter_id"]: position for position, entry in enumerate(weak)}
    candidates = []
    for entry in challenges.list_challenges(app):
        if entry["status"] not in ("new", "started"):
            continue
        item = content.get_item(app, entry["id"])
        if not isinstance(item, Challenge) or not item.test_command or not challenges.platform_supported(item) \
                or challenges.missing_tools(item):
            continue
        matches = [s for s in entry["skills"] if s in rank]
        best = min((rank[s] for s in matches), default=len(rank) + 1)
        candidates.append(((entry["status"] != "started", best, entry["difficulty"] or 3, entry["id"]), entry, matches))
    if not candidates:
        return None
    _key, entry, matches = min(candidates, key=lambda c: c[0])
    if entry["status"] == "started":
        reason, command = "you started it", f"eng challenge test {entry['id']}"
    elif matches:
        reason, command = f"exercises a weak area: {min(matches, key=rank.__getitem__)}", f"eng challenge start {entry['id']}"
    else:
        reason, command = "easiest unsolved challenge", f"eng challenge start {entry['id']}"
    return _action("challenge", entry["id"], entry["title"], reason, command)


def recommendations(app: App, chapter_rows: list[ChapterMastery] | None = None) -> list[dict[str, Any]]:
    """What to do next, in order: due reviews (then new cards), the next unfinished chapter, an
    unsolved challenge for the weakest skills. Each entry has a ``reason`` and a ``command``."""
    rows = chapter_mastery(app) if chapter_rows is None else chapter_rows
    queue = srs.build_queue(app)
    actions = []
    fresh = min(queue.new_available, queue.new_left_today)
    if queue.due_total and queue.reviews_left_today:
        actions.append(_action("review", None, f"{queue.due_total} flashcard(s) due", "reviews lose value every day they wait",
                               "eng review"))
    elif fresh:
        actions.append(_action("review", None, f"{fresh} new flashcard(s) from chapters you started",
                               "no reviews are due, so introduce new cards", "eng review"))
    for action in (_chapter_action(app, rows), _challenge_action(app, weakest_areas(app, 10, rows))):
        if action:
            actions.append(action)
    return actions


def progress_by_part(app: App, chapter_rows: list[ChapterMastery] | None = None) -> list[dict[str, Any]]:
    """Per textbook part: planned / written / read (self-reported) and quiz-passed (evidence)."""
    rows = chapter_mastery(app) if chapter_rows is None else chapter_rows
    levels: dict[int | None, list[int]] = {}
    for row in rows:
        levels.setdefault(row.part, []).append(row.level)
    return [{"number": p["number"], "title": p["title"], "planned": p["planned"], "written": p["written"],
             "read": p["read"], "reading": p["reading"],
             "quiz_passed": sum(level >= 1 for level in levels.get(p["number"], [])),
             "mean_level": round(sum(levels.get(p["number"], [])) / max(1, len(levels.get(p["number"], []))), 2)}
            for p in chapters.parts_overview(app)]
