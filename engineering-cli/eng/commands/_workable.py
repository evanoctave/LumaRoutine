"""Actions shared by ``eng challenge`` and ``eng lab`` (both run on eng.core.challenges)."""
from __future__ import annotations

from typing import Any, Callable

from eng.core import challenges
from eng.core.content import Workable
from eng.core.textutil import read_text, split_front_matter
from eng.ui import Context

Resolver = Callable[[Context, str], Workable]


def add_actions(actions, kind: str, resolve: Resolver) -> None:
    """Register start / test / solution / giveup / reset for ``kind``."""
    def action(name: str, help_text: str, func: Callable[..., int]):
        p = actions.add_parser(name, help=help_text)
        p.add_argument("id", metavar="ID")
        p.set_defaults(func=lambda args, ctx: func(args, ctx, resolve(ctx, args.id)))
        return p

    action("start", "copy it to your workspace (never overwrites existing work)", start)
    p = action("test", "run its tests in your workspace and record the result", test)
    p.add_argument("--timeout", type=int, metavar="SECONDS", help="override the manifest's time limit")
    p.add_argument("--json", action="store_true", help="machine-readable output")
    action("solution", "show the reference solution (locked until solved or given up)", solution)
    p = action("giveup", "give up: unlocks the solution, permanently not counted as solved", giveup)
    p.add_argument("--yes", action="store_true", help="do not ask for confirmation")
    p = action("reset", "replace the workspace with a fresh copy (the old one goes to workspaces/.trash)", reset)
    p.add_argument("--yes", action="store_true", help="do not ask for confirmation")


def show_readme(ctx: Context, item: Workable) -> None:
    path = ctx.app.abspath(item.dir) / str(item.data.get("readme") or "README.md")
    text, problem = read_text(path)
    if text is None:
        ctx.warn(f"no readable README for {item.id}: {problem}")
        return
    ctx.page(split_front_matter(text)[1])


def start(args: Any, ctx: Context, item: Workable) -> int:
    if not challenges.platform_supported(item):
        ctx.warn(f"{item.id} is not marked as supported on this platform ({', '.join(item.data.get('platforms') or [])}).")
    result = challenges.start(ctx.app, item)
    ctx.print(f"{'Workspace created' if result['created'] else 'Already started, workspace unchanged'}: {result['workspace']}")
    missing = challenges.missing_tools(item)
    if missing:
        ctx.warn(f"tools not on PATH: {', '.join(missing)}")
    if item.data.get("editable"):
        ctx.print(f"  edit: {', '.join(item.data['editable'])}")
    if item.commands.get("run"):
        ctx.print(f"  see the symptom: {item.commands['run']}")
    if item.test_command:
        ctx.print(f"  check your work: eng {item.kind} test {item.id}", "cyan")
    return 0


def test(args: Any, ctx: Context, item: Workable) -> int:
    if args.timeout is not None and args.timeout < 1:
        raise challenges.StateError("--timeout must be at least 1 second.")
    run = challenges.run_tests(ctx.app, item, args.timeout)
    if args.json:
        ctx.emit_json(run.to_dict())
    else:
        ctx.print(f"$ {run.command}", "dim")
        ctx.print(run.output.rstrip())
    if run.passed and run.tampered:
        ctx.print(f"Tests exit 0, but read-only files were changed: {', '.join(run.tampered)}. This run does not count; "
                  "restore them and test again.", "yellow")
        return 1
    if not run.passed:
        ctx.print(f"FAILED (exit code {run.exit_code}, {run.duration_s:.1f} s)", "red")
        return 1
    ctx.print(f"PASSED ({run.duration_s:.1f} s)", "green")
    if run.newly_solved:
        ctx.print(f"Solved. Compare with the reference: eng {item.kind} solution {item.id}", "green")
    elif run.status == "gave_up":
        ctx.print("You gave up on this one earlier, so it is not counted as solved.")
    return 0


def solution(args: Any, ctx: Context, item: Workable) -> int:
    result = challenges.solution(ctx.app, item)
    if result["text"]:
        ctx.page(split_front_matter(result["text"])[1])
    ctx.print(f"Reference files in {result['directory']}:", "bold")
    ctx.table([(name,) for name in result["files"]])
    return 0


def giveup(args: Any, ctx: Context, item: Workable) -> int:
    if challenges.status_of(ctx.app, item.id) != "started":
        challenges.give_up(ctx.app, item, confirm=False)     # explains why there is nothing to give up
        ctx.print(f"You already gave up on {item.id}.")
        return 0
    if not ctx.confirm(f"Give up on {item.id}? This is permanent: it will never count as solved.", args.yes):
        ctx.print("Not changed.")
        return 2
    challenges.give_up(ctx.app, item, confirm=True)
    ctx.print(f"Recorded. The solution is unlocked: eng {item.kind} solution {item.id}")
    return 0


def reset(args: Any, ctx: Context, item: Workable) -> int:
    if challenges.work_row(ctx.app, item.id) is not None \
            and not ctx.confirm(f"Replace your workspace of {item.id} with a fresh copy?", args.yes):
        ctx.print("Not changed.")
        return 2
    result = challenges.reset(ctx.app, item, confirm=True)
    ctx.print(f"Fresh copy in {result['workspace']}")
    if result["previous"]:
        ctx.print(f"  previous work moved to {result['previous']}", "dim")
    return 0
