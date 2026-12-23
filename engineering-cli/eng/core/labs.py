"""Labs: listing, status and completion records.

Workspaces and automated tests are handled by :mod:`eng.core.challenges` (a lab with a test
command is started and tested exactly like a challenge). What is specific to labs is the
**completion record**: bench work cannot be checked by software, so ``done`` stores the
learner's own dated statement, including an explicit yes/no on whether the result was
validated on physical hardware. The program records that statement; it never asserts it.
"""
from __future__ import annotations

from typing import Any

from . import activity, challenges, content, db
from .app import App
from .content import Lab
from .errors import NotFoundError

TRACKS = ("firmware", "hardware", "chapter")


def get_lab(app: App, ref: str) -> Lab:
    """Resolve a lab id, a unique fragment, or a chapter reference (its chapter lab)."""
    content.ensure_index(app)
    exact = content.get_item(app, ref)
    if exact is None and content.is_chapter_number(ref):
        exact = content.resolve(app, ref, "chapter")
    if exact is not None and exact.kind == "chapter":
        if not exact.data.get("lab_id"):
            raise NotFoundError(f"Chapter {exact.id} has no lab with starter files yet.")
        exact = content.get_item(app, exact.data["lab_id"])
    item = exact if exact is not None and exact.kind == "lab" else content.resolve(app, ref, "lab")
    assert isinstance(item, Lab)
    return item


def lab_state(app: App, lab: Lab) -> dict[str, Any]:
    """Status of one lab: ``new`` | ``started`` | ``tests-passed`` | ``done`` plus the facts
    behind it."""
    row = challenges.work_row(app, lab.id)
    completion = db.query_one(app.conn, "SELECT * FROM lab_completions WHERE lab_id = ? ORDER BY id DESC LIMIT 1",
                              (lab.id,))
    tests_passed = challenges.has_counting_pass(app, lab.id)
    if completion:
        status = "done"
    elif tests_passed:
        status = "tests-passed"
    elif row:
        status = "started"
    else:
        status = "new"
    return {"status": status, "started": row is not None, "automated": bool(lab.test_command),
            "tests_passed": tests_passed, "gave_up": bool(row and row["status"] == "gave_up"),
            "completion": completion}


def list_labs(app: App, track: str | None = None, status: str | None = None) -> list[dict[str, Any]]:
    """All labs (manifest labs and chapter labs) with their status."""
    content.ensure_index(app)
    result = []
    for lab in content.list_items(app, kind="lab"):
        assert isinstance(lab, Lab)
        if track and lab.track != track:
            continue
        state = lab_state(app, lab)
        if status and state["status"] != status:
            continue
        validation = lab.data.get("validation") or {}
        result.append({"id": lab.id, "title": lab.title, "track": lab.track, "difficulty": lab.difficulty,
                       "estimated_hours": lab.data.get("estimated_hours"), "platforms": lab.data.get("platforms") or [],
                       "prerequisites": lab.prerequisites, "automated": state["automated"],
                       "status": state["status"], "path": lab.dir,
                       # what the *content author* states about the lab itself:
                       "author_physically_validated": bool(validation.get("physically_validated"))})
    result.sort(key=lambda entry: (TRACKS.index(entry["track"]) if entry["track"] in TRACKS else 9, entry["id"]))
    return result


def mark_done(app: App, lab: Lab, physically_validated: bool, note: str = "") -> dict[str, Any]:
    """Record the learner's completion statement for a lab.

    ``physically_validated`` must be given explicitly by the caller (the CLI refuses to guess);
    the stored ``statement`` spells out who said what and when. ``tests_passed`` is filled from
    recorded test runs: 1/0 when the lab has an automated test, NULL when it has none.
    """
    tests_passed: int | None = None
    if lab.test_command:
        tests_passed = int(challenges.has_counting_pass(app, lab.id))
    today = app.today_iso()
    statement = (f"Statement by the user on {today}: I completed lab {lab.id}. "
                 f"Validated on physical hardware: {'yes' if physically_validated else 'no'}.")
    with db.transaction(app.conn) as conn:
        completion_id = db.insert(conn, "lab_completions", {
            "lab_id": lab.id, "ts": app.now_iso(), "day": today, "note": note.strip(),
            "physically_validated": int(bool(physically_validated)), "statement": statement,
            "tests_passed": tests_passed})
        activity.log_event(app, "lab_done", lab.id, {"physically_validated": bool(physically_validated),
                                                    "tests_passed": tests_passed})
    return db.query_one(app.conn, "SELECT * FROM lab_completions WHERE id = ?", (completion_id,)) or {}


def completions(app: App, lab_id: str | None = None) -> list[dict[str, Any]]:
    """Completion records, newest first."""
    if lab_id:
        return db.query_all(app.conn, "SELECT * FROM lab_completions WHERE lab_id = ? ORDER BY id DESC", (lab_id,))
    return db.query_all(app.conn, "SELECT * FROM lab_completions ORDER BY id DESC")


def counts_as_evidence(app: App, lab: Lab) -> bool:
    """Whether this lab counts as *applied* evidence for mastery (rules in docs/DATA_MODEL.md):
    a lab with an automated test needs a recorded passing run and no give-up; a lab without
    one (bench work) needs a completion statement."""
    state = lab_state(app, lab)
    if state["gave_up"]:
        return False
    if state["automated"]:
        return state["tests_passed"]
    return state["completion"] is not None
