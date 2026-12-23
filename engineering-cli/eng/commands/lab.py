"""``eng lab`` - firmware, hardware and chapter labs."""
from __future__ import annotations

from eng.core import challenges, labs
from eng.core.content import Workable
from eng.ui import Context, EndOfInput

from . import _workable


def _resolve(ctx: Context, ref: str) -> Workable:
    return labs.get_lab(ctx.app, ref)


def _yes_no(raw: str) -> bool:
    word = raw.lower()
    if word in ("y", "yes"):
        return True
    if word in ("n", "no"):
        return False
    raise ValueError("answer yes or no")


def register(subparsers) -> None:
    p = subparsers.add_parser("lab", help="firmware, hardware and chapter labs",
                              description="ID is a lab id, a unique part of one, or a chapter id (its chapter lab).")
    p.set_defaults(func=run_list, track=None, status=None, json=False)
    actions = p.add_subparsers(dest="action", metavar="ACTION")
    a = actions.add_parser("list", help="list labs with their status")
    a.add_argument("--track", choices=labs.TRACKS)
    a.add_argument("--status", choices=("new", "started", "tests-passed", "done"))
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_list)
    a = actions.add_parser("show", help="read the lab instructions, status and safety notes")
    a.add_argument("id", metavar="ID")
    a.set_defaults(func=run_show)
    _workable.add_actions(actions, "lab", _resolve)
    a = actions.add_parser("done", help="record that you completed a lab",
                           description="Stores YOUR dated statement, including whether you validated the result on "
                                       "physical hardware. The software cannot check that and never assumes it.")
    a.add_argument("id", metavar="ID")
    a.add_argument("--note", default="", help="what you did or observed")
    a.add_argument("--physical", choices=("yes", "no"), help="validated on physical hardware? (asked if omitted)")
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_done)


def run_list(args, ctx: Context) -> int:
    rows = labs.list_labs(ctx.app, args.track, args.status)
    if args.json:
        ctx.emit_json(rows)
        return 0
    ctx.table([(r["status"], r["id"], r["track"], f"d{r['difficulty'] or '?'}", "tests" if r["automated"] else "",
                r["title"]) for r in rows], ("status", "id", "track", "", "", "title"))
    ctx.print(f"{len(rows)} lab(s)")
    return 0


def run_show(args, ctx: Context) -> int:
    lab = labs.get_lab(ctx.app, args.id)
    ctx.print(f"{lab.id}  {lab.track}  status: {labs.lab_state(ctx.app, lab)['status']}", "dim")
    for note in lab.data.get("safety") or []:
        ctx.print(f"SAFETY: {note}", "yellow")
    _workable.show_readme(ctx, lab)
    return 0


def run_done(args, ctx: Context) -> int:
    lab = labs.get_lab(ctx.app, args.id)
    if args.physical is not None:
        physical = args.physical == "yes"
    else:
        try:
            physical = ctx.ask_valid("Did you validate the result on physical hardware? (yes/no) ", _yes_no)
        except EndOfInput:
            raise challenges.StateError("Nothing recorded: say explicitly whether you validated it on hardware "
                                        "(--physical yes or --physical no).") from None
    record = labs.mark_done(ctx.app, lab, physical, args.note)
    if args.json:
        ctx.emit_json(record)
    ctx.print(record["statement"])
    if record["tests_passed"] == 0:
        ctx.print(f"Its automated tests have no recorded pass, so it does not count as mastery evidence yet: "
                  f"eng lab test {lab.id}", "yellow")
    return 0
