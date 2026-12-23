"""Career tracking: applications, contacts and the accomplishments database.

This module stores what the learner typed and nothing else. In particular it never fills in,
estimates or rephrases an accomplishment: empty metric fields stay empty, and
``verified_by_me`` is false until the learner sets it. Editing the claims of a verified
accomplishment clears the flag, because the statement that was verified no longer exists.
"""
from __future__ import annotations

import json
from typing import Any, Sequence

from . import activity, db
from .app import App
from .errors import ConfirmationRequired, NotFoundError
from .projects import InvalidValueError, check_choice, check_day, check_fields, check_text

APPLICATION_STATUSES = ("planned", "applied", "online-assessment", "interview", "offer", "rejected", "withdrawn")
CLOSED_STATUSES = ("rejected", "withdrawn")
_CLAIM_FIELDS = {"date", "title", "situation", "action", "result", "metric_name", "metric_value", "metric_unit"}
_ACCOMPLISHMENT_FIELDS = _CLAIM_FIELDS | {"evidence", "tags", "verified_by_me"}
_APPLICATION_FIELDS = {"company", "role", "link", "notes"}
_CONTACT_FIELDS = {"name", "company", "role", "link", "notes", "last_contact_on", "application_id"}


def _get(app: App, table: str, row_id: int, what: str) -> dict[str, Any]:
    row = db.query_one(app.conn, f"SELECT * FROM {table} WHERE id = ?", (row_id,))
    if row is None:
        raise NotFoundError(f"No {what} with id {row_id}.")
    return row


def _delete(app: App, table: str, row_id: int, what: str, confirm: bool) -> None:
    _get(app, table, row_id, what)
    if not confirm:
        raise ConfirmationRequired(f"Deleting {what} {row_id} cannot be undone. Re-run with --yes to confirm.")
    app.conn.execute(f"DELETE FROM {table} WHERE id = ?", (row_id,))


# --------------------------------------------------------------------------- applications
def add_application(app: App, company: str, role: str, link: str | None = None, status: str = "planned",
                    date: str | None = None, notes: str = "") -> dict[str, Any]:
    """Create an application; its first status is recorded in the history with ``date`` (today)."""
    check_choice(status, APPLICATION_STATUSES, "status")
    company, role = check_text(company, "company"), check_text(role, "role")
    now = app.now_iso()
    with db.transaction(app.conn) as conn:
        application_id = db.insert(conn, "applications", {
            "company": company, "role": role, "link": link, "status": status, "notes": notes.strip(),
            "created_at": now, "updated_at": now})
        db.insert(conn, "application_status_history", {
            "application_id": application_id, "status": status, "date": check_day(date) or app.today_iso(), "note": ""})
        activity.log_event(app, "application", str(application_id), {"status": status})
    return get_application(app, application_id)


def get_application(app: App, application_id: int) -> dict[str, Any]:
    """The application with its ``history`` (oldest first) and linked ``contacts``."""
    row = _get(app, "applications", application_id, "application")
    row["history"] = db.query_all(app.conn, "SELECT id, status, date, note FROM application_status_history "
                                            "WHERE application_id = ? ORDER BY date, id", (application_id,))
    row["contacts"] = db.query_all(app.conn, "SELECT * FROM contacts WHERE application_id = ? ORDER BY name",
                                   (application_id,))
    return row


def list_applications(app: App, status: str | None = None, open_only: bool = False) -> list[dict[str, Any]]:
    where, params = ["1 = 1"], []
    if status:
        where.append("a.status = ?")
        params.append(check_choice(status, APPLICATION_STATUSES, "status"))
    if open_only:
        where.append("a.status NOT IN ('rejected','withdrawn')")
    return db.query_all(app.conn, "SELECT a.*, (SELECT MAX(date) FROM application_status_history h "
                                  "WHERE h.application_id = a.id) AS last_status_date FROM applications a "
                                  f"WHERE {' AND '.join(where)} ORDER BY a.updated_at DESC, a.id DESC", params)


def set_application_status(app: App, application_id: int, status: str, date: str | None = None,
                           note: str = "") -> dict[str, Any]:
    """Move an application through the pipeline; every change is kept in the dated history."""
    _get(app, "applications", application_id, "application")
    check_choice(status, APPLICATION_STATUSES, "status")
    with db.transaction(app.conn) as conn:
        db.insert(conn, "application_status_history", {
            "application_id": application_id, "status": status, "date": check_day(date) or app.today_iso(),
            "note": note.strip()})
        # The current status is the latest *dated* one: back-filling an old step must not win.
        latest = db.scalar(conn, "SELECT status FROM application_status_history WHERE application_id = ? "
                                 "ORDER BY date DESC, id DESC LIMIT 1", (application_id,))
        db.update(conn, "applications", {"status": latest, "updated_at": app.now_iso()}, "id = ?", (application_id,))
        activity.log_event(app, "application", str(application_id), {"status": status})
    return get_application(app, application_id)


def update_application(app: App, application_id: int, **changes: Any) -> dict[str, Any]:
    """Change company, role, link or notes (status changes go through :func:`set_application_status`)."""
    _get(app, "applications", application_id, "application")
    check_fields(changes, _APPLICATION_FIELDS, "application")
    for key in ("company", "role"):
        if key in changes:
            changes[key] = check_text(changes[key], key)
    db.update(app.conn, "applications", {**changes, "updated_at": app.now_iso()}, "id = ?", (application_id,))
    return get_application(app, application_id)


def delete_application(app: App, application_id: int, confirm: bool = False) -> None:
    _delete(app, "applications", application_id, "application", confirm)


def pipeline(app: App) -> dict[str, int]:
    """Applications per current status, every status present, in pipeline order."""
    found = {r["status"]: r["n"] for r in app.conn.execute(
        "SELECT status, COUNT(*) AS n FROM applications GROUP BY status")}
    return {status: found.get(status, 0) for status in APPLICATION_STATUSES}


# --------------------------------------------------------------------------- contacts
def add_contact(app: App, name: str, company: str | None = None, role: str | None = None,
                link: str | None = None, notes: str = "", last_contact_on: str | None = None,
                application_id: int | None = None) -> dict[str, Any]:
    if application_id is not None:
        _get(app, "applications", application_id, "application")
    contact_id = db.insert(app.conn, "contacts", {
        "name": check_text(name, "contact name"), "company": company, "role": role, "link": link,
        "notes": notes.strip(), "last_contact_on": check_day(last_contact_on, "last_contact_on"),
        "application_id": application_id, "created_at": app.now_iso()})
    return _get(app, "contacts", contact_id, "contact")


def list_contacts(app: App) -> list[dict[str, Any]]:
    return db.query_all(app.conn, "SELECT * FROM contacts ORDER BY name COLLATE NOCASE, id")


def update_contact(app: App, contact_id: int, **changes: Any) -> dict[str, Any]:
    _get(app, "contacts", contact_id, "contact")
    check_fields(changes, _CONTACT_FIELDS, "contact")
    if "name" in changes:
        changes["name"] = check_text(changes["name"], "contact name")
    if "last_contact_on" in changes:
        changes["last_contact_on"] = check_day(changes["last_contact_on"], "last_contact_on")
    if changes.get("application_id") is not None:
        _get(app, "applications", changes["application_id"], "application")
    if changes:
        db.update(app.conn, "contacts", changes, "id = ?", (contact_id,))
    return _get(app, "contacts", contact_id, "contact")


def delete_contact(app: App, contact_id: int, confirm: bool = False) -> None:
    _delete(app, "contacts", contact_id, "contact", confirm)


# --------------------------------------------------------------------------- accomplishments
def _tags(value: Sequence[str] | None) -> str:
    if isinstance(value, str):
        raise InvalidValueError("tags must be a list of words, not one string.")
    return json.dumps(sorted({str(t).strip() for t in value or [] if str(t).strip()}))


def _accomplishment(row: dict[str, Any]) -> dict[str, Any]:
    row["tags"] = json.loads(row["tags"] or "[]")
    row["verified_by_me"] = bool(row["verified_by_me"])
    row["missing"] = [f for f in ("situation", "action", "result", "metric_value", "evidence") if not row[f]]
    return row


def add_accomplishment(app: App, title: str, date: str | None = None, situation: str = "", action: str = "",
                       result: str = "", metric_name: str | None = None, metric_value: str | None = None,
                       metric_unit: str | None = None, evidence: str | None = None,
                       tags: Sequence[str] | None = None, verified_by_me: bool = False) -> dict[str, Any]:
    """Store an accomplishment exactly as given. Fields left out stay empty."""
    now = app.now_iso()
    with db.transaction(app.conn) as conn:
        row_id = db.insert(conn, "accomplishments", {
            "date": check_day(date) or app.today_iso(), "title": check_text(title, "title"),
            "situation": situation.strip(), "action": action.strip(), "result": result.strip(),
            "metric_name": metric_name or None, "metric_value": metric_value or None,
            "metric_unit": metric_unit or None, "evidence": evidence or None, "tags": _tags(tags),
            "verified_by_me": int(verified_by_me is True), "created_at": now, "updated_at": now})
        activity.log_event(app, "accomplishment", str(row_id), {})
    return get_accomplishment(app, row_id)


def get_accomplishment(app: App, accomplishment_id: int) -> dict[str, Any]:
    """One accomplishment; ``missing`` lists the empty fields the learner may still fill in."""
    return _accomplishment(_get(app, "accomplishments", accomplishment_id, "accomplishment"))


def list_accomplishments(app: App, tag: str | None = None, verified_only: bool = False) -> list[dict[str, Any]]:
    rows = [_accomplishment(r) for r in db.query_all(app.conn, "SELECT * FROM accomplishments ORDER BY date DESC, id DESC")]
    return [r for r in rows if (tag is None or tag in r["tags"]) and (r["verified_by_me"] or not verified_only)]


def update_accomplishment(app: App, accomplishment_id: int, **changes: Any) -> dict[str, Any]:
    """Edit fields. Changing a claim resets ``verified_by_me`` unless it is set in the same call."""
    current = get_accomplishment(app, accomplishment_id)
    check_fields(changes, _ACCOMPLISHMENT_FIELDS, "accomplishment")
    if "title" in changes:
        changes["title"] = check_text(changes["title"], "title")
    if "date" in changes:
        changes["date"] = check_day(changes["date"]) or current["date"]
    if any(k in _CLAIM_FIELDS and v != current[k] for k, v in changes.items()):
        changes.setdefault("verified_by_me", False)
    if "tags" in changes:
        changes["tags"] = _tags(changes["tags"])
    if "verified_by_me" in changes:
        changes["verified_by_me"] = int(changes["verified_by_me"] is True)
    db.update(app.conn, "accomplishments", {**changes, "updated_at": app.now_iso()}, "id = ?", (accomplishment_id,))
    return get_accomplishment(app, accomplishment_id)


def delete_accomplishment(app: App, accomplishment_id: int, confirm: bool = False) -> None:
    _delete(app, "accomplishments", accomplishment_id, "accomplishment", confirm)
