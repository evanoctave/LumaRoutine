"""``eng index`` - (re)build the content index and report content problems."""
from __future__ import annotations

from eng.core import content
from eng.ui import Context


def register(subparsers) -> None:
    p = subparsers.add_parser("index", help="(re)build the content index and list content problems",
                              description="Scan the repository and update the index. Incremental: only changed "
                                          "files are read again. Other commands do this automatically.")
    p.add_argument("--full", action="store_true", help="discard the cached index and read every file")
    p.add_argument("--strict", action="store_true", help="exit with status 1 if there is any problem")
    p.add_argument("--errors-only", action="store_true", help="do not list warnings")
    p.add_argument("--json", action="store_true", help="machine-readable output")
    p.set_defaults(func=run)


def run(args, ctx: Context) -> int:
    report = content.build_index(ctx.app, full=args.full)
    problems = [p for p in report.problems if not args.errors_only or p.severity == "error"]
    if args.json:
        ctx.emit_json({**report.to_dict(), "problems": [p.to_dict() for p in problems]})
    else:
        ctx.heading(f"Indexed {report.files_seen} files in {report.seconds:.2f} s "
                    f"({report.files_parsed} read, {report.files_removed} removed, search: {report.search_mode})")
        ctx.table([(kind.replace("_", " "), n) for kind, n in report.counts.items()])
        for p in problems:
            ctx.print(f"{p.severity}: {p.path}: {p.message}", "red" if p.severity == "error" else "yellow")
        errors = sum(p.severity == "error" for p in report.problems)
        ctx.print(f"{errors} error(s), {len(report.problems) - errors} warning(s)")
    return 1 if args.strict and problems else 0
