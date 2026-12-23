"""``eng status`` - the dashboard."""
from __future__ import annotations

from typing import Any

from eng.core import activity, assessments, backup, challenges, content, db, mastery, projects, srs
from eng.core.app import App
from eng.ui import Context, bar


def register(subparsers) -> None:
    p = subparsers.add_parser("status", help="dashboard: due reviews, streak, progress, mastery, projects, next actions",
                              description="Everything shown is computed from recorded results, never from time spent.")
    p.add_argument("--json", action="store_true", help="machine-readable output")
    p.set_defaults(func=run)


def collect(app: App) -> dict[str, Any]:
    """All dashboard data as one JSON-friendly dict."""
    content.ensure_index(app)
    rows = mastery.chapter_mastery(app)
    running = db.query_all(app.conn, "SELECT id, assessment_id, deadline_at FROM assessment_attempts "
                                     "WHERE status = 'in_progress' ORDER BY id")
    for attempt in running:
        attempt["seconds_remaining"] = assessments.seconds_remaining(app, attempt)
    return {
        "today": app.today_iso(), "reviews": srs.summary(app), "streak": activity.streak(app).to_dict(),
        "parts": mastery.progress_by_part(app, rows), "domains": mastery.domain_mastery(app, rows),
        "weakest": mastery.weakest_areas(app, 3, rows), "challenges": challenges.summary(app),
        "projects": projects.list_projects(app, "active"), "assessments_in_progress": running,
        "recommendations": mastery.recommendations(app, rows), "backup_age_days": backup.last_backup_age_days(app)}


def run(args, ctx: Context) -> int:
    data = collect(ctx.app)
    if args.json:
        ctx.emit_json(data)
        return 0
    reviews, streak, solved = data["reviews"], data["streak"], data["challenges"]
    ctx.heading(f"Engineering OS - {data['today']}")
    ctx.print(f"  Reviews due: {reviews['due_today']}   done today: {reviews['reviews_today']}   "
              f"new cards available: {reviews['new_available']}")
    note = "" if streak["studied_today"] else "  (nothing recorded today yet)"
    ctx.print(f"  Streak: {streak['current']} day(s), longest {streak['longest']}{note}")
    ctx.print(f"  Challenges: {solved['solved']} solved, {solved['started']} in progress, "
              f"{solved['gave_up']} given up, {solved['total']} available")
    for attempt in data["assessments_in_progress"]:
        minutes = attempt["seconds_remaining"] // 60
        ctx.print(f"  Assessment running: {attempt['assessment_id']} "
                  f"({f'{minutes} min left' if minutes >= 0 else 'deadline passed'})", "yellow")
    ctx.print()
    ctx.heading("Textbook (bar = chapters whose quiz you passed, out of all planned)")
    ctx.table([(f"{p['number']}", p["title"], bar(p["quiz_passed"], p["planned"]),
                f"{p['quiz_passed']}/{p['planned']} passed", f"{p['read']} read", f"{p['written']} written")
               for p in data["parts"]])
    if not data["parts"]:
        ctx.print("  No textbook content indexed.")
    ctx.print()
    ctx.heading("Mastery by domain (0-4, from evidence only)")
    evident = [d for d in data["domains"] if d["with_evidence"]]
    ctx.table([(d["domain"], f"level {d['level']}", f"mean {d['mean']:.2f}",
                f"{d['with_evidence']}/{d['chapters']} chapters with evidence") for d in evident])
    if not evident:
        ctx.print("  No evidence yet: pass a chapter quiz to start.")
    if data["weakest"]:
        ctx.print("  Weakest: " + "; ".join(f"{w['label']} {w['title']} ({w['reason']})" for w in data["weakest"]))
    ctx.print()
    ctx.heading("Active projects")
    for p in data["projects"]:
        milestone = p["next_milestone"]
        due = f" (due {milestone['due_date']})" if milestone and milestone["due_date"] else ""
        ctx.print(f"  {p['name']}: {p['open_tasks']} open task(s)"
                  + (f", next milestone: {milestone['title']}{due}" if milestone else ", no open milestone"))
    if not data["projects"]:
        ctx.print("  None recorded.")
    ctx.print()
    ctx.heading("Do next")
    for number, action in enumerate(data["recommendations"], start=1):
        ctx.print(f"  {number}. {action['title']} - {action['reason']}")
        ctx.print(f"     {action['command']}", "cyan")
    if not data["recommendations"]:
        ctx.print("  Nothing to recommend: everything available is done.")
    return 0
