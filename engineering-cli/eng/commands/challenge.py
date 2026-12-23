"""``eng challenge`` - debugging and programming challenges."""
from __future__ import annotations

from eng.core import challenges
from eng.core.content import Workable
from eng.ui import Context

from . import _workable


def _resolve(ctx: Context, ref: str) -> Workable:
    return challenges.get_workable(ctx.app, ref, "challenge")


def register(subparsers) -> None:
    p = subparsers.add_parser("challenge", help="debugging and programming challenges",
                              description="ID is a challenge id or a unique part of one (e.g. dbg-017). Work happens in a "
                                          "copy under your data directory; the repository is never modified.")
    p.set_defaults(func=run_list, kind=None, category=None, difficulty=None, status=None, json=False)
    actions = p.add_subparsers(dest="action", metavar="ACTION")
    a = actions.add_parser("list", help="list challenges with their status")
    a.add_argument("--kind", choices=("debugging", "programming", "firmware", "design"))
    a.add_argument("--category", help="e.g. race-condition")
    a.add_argument("--difficulty", type=int, choices=range(1, 6))
    a.add_argument("--status", choices=challenges.STATUSES)
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_list)
    a = actions.add_parser("show", help="read the task description")
    a.add_argument("id", metavar="ID")
    a.set_defaults(func=run_show)
    _workable.add_actions(actions, "challenge", _resolve)
    a = actions.add_parser("hint", help="reveal the next hint (the number used is recorded)")
    a.add_argument("id", metavar="ID")
    a.add_argument("--again", action="store_true", help="show the hints already revealed, reveal nothing new")
    a.set_defaults(func=run_hint)
    a = actions.add_parser("status", help="state and test history of one challenge, or totals")
    a.add_argument("id", metavar="ID", nargs="?")
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_status)


def run_list(args, ctx: Context) -> int:
    rows = challenges.list_challenges(ctx.app, args.kind, args.category, args.difficulty, args.status)
    if args.json:
        ctx.emit_json(rows)
        return 0
    ctx.table([(r["status"], r["id"], f"d{r['difficulty'] or '?'}", r["category"], r["title"]) for r in rows],
              ("status", "id", "", "category", "title"))
    ctx.print(f"{len(rows)} challenge(s)")
    return 0


def run_show(args, ctx: Context) -> int:
    item = _resolve(ctx, args.id)
    minutes = item.data.get("estimated_minutes")
    ctx.print(f"{item.id}  difficulty {item.difficulty or '?'}  {item.data.get('category') or ''}  "
              f"{f'~{minutes} min' if minutes else ''}  status: {challenges.status_of(ctx.app, item.id)}", "dim")
    _workable.show_readme(ctx, item)
    return 0


def run_hint(args, ctx: Context) -> int:
    item = _resolve(ctx, args.id)
    if args.again:
        shown = challenges.revealed_hints(ctx.app, item)
        ctx.page("\n\n".join(shown) if shown else "No hints revealed yet.")
        return 0
    hint = challenges.reveal_hint(ctx.app, item)
    ctx.print(hint["text"])
    ctx.print(f"(hint {hint['number']} of {hint['total']}{'' if hint['new'] else '; there are no more'})", "dim")
    return 0


def run_status(args, ctx: Context) -> int:
    if args.id is None:
        totals = challenges.summary(ctx.app)
        if args.json:
            ctx.emit_json(totals)
        else:
            ctx.table([(name.replace("_", " "), n) for name, n in totals.items()])
        return 0
    item = _resolve(ctx, args.id)
    row, runs = challenges.work_row(ctx.app, item.id), challenges.test_history(ctx.app, item.id)
    if args.json:
        ctx.emit_json({"id": item.id, "status": row["status"] if row else "new", "work": row, "runs": runs})
        return 0
    ctx.heading(f"{item.id}: {row['status'] if row else 'new'}")
    if row:
        ctx.print(f"  workspace: {row['workspace']}")
        ctx.print(f"  hints used: {row['hints_revealed']}   resets: {row['reset_count']}")
    ctx.table([(r["ts"], "passed" if r["passed"] else "failed", f"exit {r['exit_code']}", f"{r['duration_s']:.1f} s",
                "read-only files changed" if r["tampered"] else "") for r in runs])
    return 0
