"""Personal project management: projects, milestones, tasks and a time log.

Plain records the learner enters. None of it feeds mastery - hours logged are not evidence of
ability - it exists to answer "what am I building, what is next, where did the time go?".
"""
from __future__ import annotations

from datetime import date
from typing import Any

from . import activity, db
from .app import App
from .errors import ConfirmationRequired, EngosError, NotFoundError

PROJECT_STATUSES = ("idea", "active", "paused", "done", "dropped")
MILESTONE_STATUSES = ("open", "done", "dropped")
TASK_STATUSES = ("todo", "doing", "done", "dropped")
PRIORITIES = {1: "high", 2: "normal", 3: "low"}

_PROJECT_FIELDS = {"name", "description", "status", "repo_path", "repo_url", "started_on", "target_date",
                   "finished_on"}
_MILESTONE_FIELDS = {"title", "due_date", "status", "done_on", "position"}
_TASK_FIELDS = {"title", "status", "priority", "due_date", "notes", "milestone_id"}
_DATE_FIELDS = {"started_on", "target_date", "finished_on", "due_date", "done_on"}


class InvalidValueError(EngosError, ValueError):
    """A field value the learner supplied is not acceptable."""

    exit_code = 2


def check_day(value: str | None, what: str = "date") -> str | None:
    """Validate a ``YYYY-MM-DD`` day; empty means "not set"."""
    if value is None or not str(value).strip():
        return None
    try:
        return date.fromisoformat(str(value).strip()).isoformat()
    except ValueError:
        raise InvalidValueError(f"{what} must be a date like 2027-05-15, got '{value}'.") from None


def check_choice(value: str, allowed: tuple[str, ...], what: str) -> str:
    if value not in allowed:
        raise InvalidValueError(f"{what} must be one of {', '.join(allowed)}, got '{value}'.")
    return value


def check_text(value: Any, what: str) -> str:
    text = str(value or "").strip()
    if not text:
        raise InvalidValueError(f"{what} must not be empty.")
    return text


def check_fields(changes: dict[str, Any], allowed: set[str], what: str) -> None:
    unknown = set(changes) - allowed
    if unknown:
        raise InvalidValueError(f"unknown {what} field(s): {', '.join(sorted(unknown))}")


def _dated(changes: dict[str, Any]) -> dict[str, Any]:
    return {k: check_day(v, k) if k in _DATE_FIELDS else v for k, v in changes.items()}


def _priority(value: Any) -> int:
    if isinstance(value, bool) or value not in PRIORITIES:
        raise InvalidValueError("priority must be 1 (high), 2 (normal) or 3 (low).")
    return int(value)


# --------------------------------------------------------------------------- projects
def create_project(app: App, name: str, description: str = "", status: str = "active",
                   repo_path: str | None = None, repo_url: str | None = None,
                   started_on: str | None = None, target_date: str | None = None) -> dict[str, Any]:
    name = check_text(name, "project name")
    check_choice(status, PROJECT_STATUSES, "status")
    if db.scalar(app.conn, "SELECT 1 FROM projects WHERE name = ?", (name,)):
        raise InvalidValueError(f"A project named '{name}' already exists.")
    now = app.now_iso()
    with db.transaction(app.conn) as conn:
        project_id = db.insert(conn, "projects", {
            "name": name, "description": description.strip(), "status": status, "repo_path": repo_path,
            "repo_url": repo_url, "started_on": check_day(started_on, "started_on"),
            "target_date": check_day(target_date, "target_date"), "created_at": now, "updated_at": now})
        activity.log_event(app, "project_created", str(project_id), {"name": name})
    return get_project(app, project_id)


def get_project(app: App, ref: int | str) -> dict[str, Any]:
    """By numeric id, exact name, or unique case-insensitive name fragment."""
    if isinstance(ref, int) or str(ref).isdigit():
        row = db.query_one(app.conn, "SELECT * FROM projects WHERE id = ?", (int(ref),))
        if row:
            return row
    text = str(ref)
    rows = db.query_all(app.conn, "SELECT * FROM projects ORDER BY id")
    exact = [r for r in rows if r["name"].lower() == text.lower()]
    matches = exact or [r for r in rows if text.lower() in r["name"].lower()]
    if len(matches) == 1:
        return matches[0]
    if matches:
        raise NotFoundError(f"'{ref}' matches several projects: {', '.join(m['name'] for m in matches)}.")
    raise NotFoundError(f"No project '{ref}'.")


def list_projects(app: App, status: str | None = None) -> list[dict[str, Any]]:
    """Projects with ``open_tasks``, ``done_tasks``, ``minutes`` logged and ``next_milestone``."""
    if status is not None:
        check_choice(status, PROJECT_STATUSES, "status")
    rows = db.query_all(
        app.conn,
        "SELECT p.*, (SELECT COUNT(*) FROM tasks t WHERE t.project_id = p.id AND t.status IN ('todo','doing')) AS open_tasks, "
        "(SELECT COUNT(*) FROM tasks t WHERE t.project_id = p.id AND t.status = 'done') AS done_tasks, "
        "(SELECT COALESCE(SUM(minutes), 0) FROM time_log l WHERE l.project_id = p.id) AS minutes "
        "FROM projects p " + ("WHERE p.status = ? " if status else "")
        + "ORDER BY CASE p.status WHEN 'active' THEN 0 WHEN 'paused' THEN 1 WHEN 'idea' THEN 2 ELSE 3 END, p.id",
        (status,) if status else ())
    for row in rows:
        row["next_milestone"] = next_milestone(app, row["id"])
    return rows


def update_project(app: App, project_id: int, **changes: Any) -> dict[str, Any]:
    """Change fields; setting ``status='done'`` fills ``finished_on`` with today if unset."""
    project = get_project(app, project_id)
    check_fields(changes, _PROJECT_FIELDS, "project")
    changes = _dated(changes)
    if "name" in changes:
        changes["name"] = check_text(changes["name"], "project name")
        if db.scalar(app.conn, "SELECT 1 FROM projects WHERE name = ? AND id <> ?", (changes["name"], project["id"])):
            raise InvalidValueError(f"A project named '{changes['name']}' already exists.")
    if "status" in changes:
        check_choice(changes["status"], PROJECT_STATUSES, "status")
        if changes["status"] == "done" and not (changes.get("finished_on") or project["finished_on"]):
            changes["finished_on"] = app.today_iso()
    db.update(app.conn, "projects", {**changes, "updated_at": app.now_iso()}, "id = ?", (project["id"],))
    return get_project(app, project["id"])


def delete_project(app: App, project_id: int, confirm: bool = False) -> None:
    """Delete a project with its milestones and tasks (time entries are kept, unlinked)."""
    project = get_project(app, project_id)
    if not confirm:
        raise ConfirmationRequired(f"Deleting project '{project['name']}' also deletes its milestones and tasks. "
                                   "Re-run with --yes to confirm (status 'dropped' keeps the history).")
    with db.transaction(app.conn) as conn:
        conn.execute("DELETE FROM projects WHERE id = ?", (project["id"],))
        activity.log_event(app, "project_deleted", str(project["id"]), {"name": project["name"]})


# --------------------------------------------------------------------------- milestones
def _row(app: App, table: str, row_id: int, what: str) -> dict[str, Any]:
    row = db.query_one(app.conn, f"SELECT * FROM {table} WHERE id = ?", (row_id,))
    if row is None:
        raise NotFoundError(f"No {what} with id {row_id}.")
    return row


def add_milestone(app: App, project_id: int, title: str, due_date: str | None = None) -> dict[str, Any]:
    project = get_project(app, project_id)
    position = db.scalar(app.conn, "SELECT MAX(position) + 1 FROM milestones WHERE project_id = ?", (project["id"],), 0)
    milestone_id = db.insert(app.conn, "milestones", {
        "project_id": project["id"], "title": check_text(title, "milestone title"),
        "due_date": check_day(due_date, "due_date"), "status": "open", "position": position})
    return _row(app, "milestones", milestone_id, "milestone")


def list_milestones(app: App, project_id: int, status: str | None = None) -> list[dict[str, Any]]:
    sql, params = "SELECT * FROM milestones WHERE project_id = ?", [project_id]
    if status:
        sql += " AND status = ?"
        params.append(check_choice(status, MILESTONE_STATUSES, "status"))
    return db.query_all(app.conn, sql + " ORDER BY position, id", params)


def next_milestone(app: App, project_id: int) -> dict[str, Any] | None:
    """The open milestone with the earliest due date; undated ones follow in list order."""
    return db.query_one(app.conn, "SELECT * FROM milestones WHERE project_id = ? AND status = 'open' "
                                  "ORDER BY due_date IS NULL, due_date, position, id LIMIT 1", (project_id,))


def update_milestone(app: App, milestone_id: int, **changes: Any) -> dict[str, Any]:
    row = _row(app, "milestones", milestone_id, "milestone")
    check_fields(changes, _MILESTONE_FIELDS, "milestone")
    changes = _dated(changes)
    if "title" in changes:
        changes["title"] = check_text(changes["title"], "milestone title")
    if "status" in changes:
        check_choice(changes["status"], MILESTONE_STATUSES, "status")
        changes.setdefault("done_on", (row["done_on"] or app.today_iso()) if changes["status"] == "done" else None)
    with db.transaction(app.conn) as conn:
        if changes:
            db.update(conn, "milestones", changes, "id = ?", (milestone_id,))
        if changes.get("status") == "done" and row["status"] != "done":
            activity.log_event(app, "milestone_done", str(milestone_id), {"title": row["title"]})
    return _row(app, "milestones", milestone_id, "milestone")


# --------------------------------------------------------------------------- tasks
def _check_milestone(app: App, project_id: int, milestone_id: int | None) -> int | None:
    if milestone_id is None:
        return None
    if _row(app, "milestones", milestone_id, "milestone")["project_id"] != project_id:
        raise InvalidValueError(f"Milestone {milestone_id} belongs to another project.")
    return milestone_id


def add_task(app: App, project_id: int, title: str, priority: int = 2, due_date: str | None = None,
             milestone_id: int | None = None, notes: str = "") -> dict[str, Any]:
    project = get_project(app, project_id)
    task_id = db.insert(app.conn, "tasks", {
        "project_id": project["id"], "milestone_id": _check_milestone(app, project["id"], milestone_id),
        "title": check_text(title, "task title"), "status": "todo", "priority": _priority(priority),
        "due_date": check_day(due_date, "due_date"), "notes": notes.strip(), "created_at": app.now_iso()})
    return _row(app, "tasks", task_id, "task")


def list_tasks(app: App, project_id: int | None = None, status: str | None = None,
               open_only: bool = False) -> list[dict[str, Any]]:
    """Tasks with ``project_name`` and ``overdue``; by status, then priority, then due date."""
    where, params = ["1 = 1"], []
    if project_id is not None:
        where.append("t.project_id = ?")
        params.append(project_id)
    if status:
        where.append("t.status = ?")
        params.append(check_choice(status, TASK_STATUSES, "status"))
    if open_only:
        where.append("t.status IN ('todo','doing')")
    rows = db.query_all(
        app.conn, "SELECT t.*, p.name AS project_name FROM tasks t JOIN projects p ON p.id = t.project_id "
        f"WHERE {' AND '.join(where)} ORDER BY CASE t.status WHEN 'doing' THEN 0 WHEN 'todo' THEN 1 ELSE 2 END, "
        "t.priority, t.due_date IS NULL, t.due_date, t.id", params)
    today = app.today_iso()
    for row in rows:
        row["overdue"] = bool(row["due_date"] and row["due_date"] < today and row["status"] in ("todo", "doing"))
    return rows


def update_task(app: App, task_id: int, **changes: Any) -> dict[str, Any]:
    row = _row(app, "tasks", task_id, "task")
    check_fields(changes, _TASK_FIELDS, "task")
    changes = _dated(changes)
    if "title" in changes:
        changes["title"] = check_text(changes["title"], "task title")
    if "priority" in changes:
        changes["priority"] = _priority(changes["priority"])
    if "milestone_id" in changes:
        _check_milestone(app, row["project_id"], changes["milestone_id"])
    if "status" in changes:
        check_choice(changes["status"], TASK_STATUSES, "status")
        changes["done_at"] = (row["done_at"] or app.now_iso()) if changes["status"] == "done" else None
    with db.transaction(app.conn) as conn:
        if changes:
            db.update(conn, "tasks", changes, "id = ?", (task_id,))
        if changes.get("status") == "done" and row["status"] != "done":
            activity.log_event(app, "task_done", str(task_id), {"title": row["title"]})
    return _row(app, "tasks", task_id, "task")


def delete_task(app: App, task_id: int, confirm: bool = False) -> None:
    row = _row(app, "tasks", task_id, "task")
    if not confirm:
        raise ConfirmationRequired(f"Deleting task '{row['title']}' cannot be undone. Re-run with --yes to confirm.")
    app.conn.execute("DELETE FROM tasks WHERE id = ?", (task_id,))


# --------------------------------------------------------------------------- time log
def log_time(app: App, minutes: int, project_id: int | None = None, task_id: int | None = None,
             ref_id: str | None = None, day: str | None = None, note: str = "") -> dict[str, Any]:
    """Record minutes worked on a project, a task (implies its project) or a content id."""
    if isinstance(minutes, bool) or not isinstance(minutes, int) or not 0 < minutes <= 24 * 60:
        raise InvalidValueError("minutes must be a whole number between 1 and 1440.")
    if task_id is not None:
        task = _row(app, "tasks", task_id, "task")
        if project_id is not None and project_id != task["project_id"]:
            raise InvalidValueError(f"Task {task_id} belongs to another project.")
        project_id = task["project_id"]
    elif project_id is not None:
        project_id = get_project(app, project_id)["id"]
    entry_id = db.insert(app.conn, "time_log", {
        "project_id": project_id, "task_id": task_id, "ref_id": ref_id,
        "day": check_day(day, "day") or app.today_iso(), "minutes": minutes, "note": note.strip(),
        "ts": app.now_iso()})
    return _row(app, "time_log", entry_id, "time entry")


def time_entries(app: App, project_id: int | None = None, since: str | None = None,
                 limit: int = 200) -> list[dict[str, Any]]:
    where, params = ["1 = 1"], []
    if project_id is not None:
        where.append("project_id = ?")
        params.append(project_id)
    if since:
        where.append("day >= ?")
        params.append(check_day(since, "since"))
    return db.query_all(app.conn, f"SELECT * FROM time_log WHERE {' AND '.join(where)} "
                                  "ORDER BY day DESC, id DESC LIMIT ?", (*params, limit))


def time_totals(app: App, since: str | None = None) -> list[dict[str, Any]]:
    """Minutes per project (``project_name`` is None for time not tied to a project)."""
    params: list[Any] = [check_day(since, "since")] if since else []
    return db.query_all(app.conn, "SELECT l.project_id, p.name AS project_name, SUM(l.minutes) AS minutes "
                                  "FROM time_log l LEFT JOIN projects p ON p.id = l.project_id "
                                  + ("WHERE l.day >= ? " if since else "")
                                  + "GROUP BY l.project_id ORDER BY minutes DESC", params)
