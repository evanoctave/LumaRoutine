"""The ``eng`` command: argument parsing, command discovery, error handling.

Adding a command (the extension point)
--------------------------------------
Create ``eng/commands/<name>.py`` that exposes ``register(subparsers)``. Nothing else has to be
edited: every module in :mod:`eng.commands` whose name does not start with ``_`` is imported and
its ``register`` is called, in alphabetical order. Example::

    from eng.ui import Context

    def register(subparsers):
        p = subparsers.add_parser("hello", help="one line for 'eng --help'", description="...")
        p.add_argument("--json", action="store_true", help="machine-readable output")
        p.set_defaults(func=run)

    def run(args, ctx: Context) -> int | None:     # return value = exit code, None = 0
        if args.json:
            ctx.emit_json({"today": ctx.app.today_iso()})
        else:
            ctx.print(ctx.app.today_iso())

Rules: read input with ``ctx.ask`` and write with ``ctx.print`` (so tests can script both), call
only :mod:`eng.core` for logic, and let :class:`eng.core.errors.EngosError` propagate - this
module prints its message and maps it to an exit code. An argument with ``dest="json"``
automatically moves human output to stderr.

A module that fails to import is reported on stderr and skipped, so one broken command cannot
take the others down.

Exit codes: 0 success; 1 the operation failed (tests failed, bad content, locked solution);
2 wrong usage, unknown id, or confirmation missing; 3 environment problem (repository, database
or tools missing); 130 interrupted.
"""
from __future__ import annotations

import argparse
import importlib
import os
import pkgutil
import sys
from pathlib import Path
from typing import IO, Sequence

from . import __version__, commands
from .core.errors import EngosError
from .ui import Context, EndOfInput


def discover(stderr: IO[str]) -> list[tuple[str, object]]:
    """``(name, module)`` for every command module, reporting the ones that cannot be imported."""
    found = []
    for info in sorted(pkgutil.iter_modules(commands.__path__), key=lambda i: i.name):
        if info.name.startswith("_"):
            continue
        try:
            module = importlib.import_module(f"{commands.__name__}.{info.name}")
        except Exception as exc:  # noqa: BLE001 - isolate faults of a single command
            stderr.write(f"warning: command module '{info.name}' is unavailable ({type(exc).__name__}: {exc})\n")
            continue
        if callable(getattr(module, "register", None)):
            found.append((info.name, module))
    return found


def build_parser(stderr: IO[str] | None = None) -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="eng", description="Engineering OS: learn, practise, review and track - offline.",
        epilog="Start with 'eng status'. User data lives in $ENGOS_HOME (default ~/.engineering-os).")
    parser.add_argument("--version", action="version", version=f"eng {__version__}")
    parser.add_argument("--root", type=Path, metavar="DIR", help="content repository (default: $ENGOS_ROOT or auto-detected)")
    parser.add_argument("--home", type=Path, metavar="DIR", help="user data directory (default: $ENGOS_HOME or ~/.engineering-os)")
    parser.add_argument("--no-color", action="store_true", help="never use colour (also: NO_COLOR=1)")
    parser.add_argument("--debug", action="store_true", help="show a traceback for errors")
    subparsers = parser.add_subparsers(dest="command", metavar="COMMAND")
    for _name, module in discover(stderr or sys.stderr):
        module.register(subparsers)  # type: ignore[attr-defined]
    return parser


def main(argv: Sequence[str] | None = None, stdin: IO[str] | None = None, stdout: IO[str] | None = None,
         stderr: IO[str] | None = None) -> int:
    """Run one command and return its exit code (streams are injectable for tests)."""
    err = stderr or sys.stderr
    parser = build_parser(err)
    args = parser.parse_args(argv)
    ctx = Context(stdin=stdin or sys.stdin, stdout=stdout or sys.stdout, stderr=err, root=args.root,
                  home=args.home, no_color=args.no_color, json_mode=bool(getattr(args, "json", False)))
    if not getattr(args, "func", None):
        parser.print_help(ctx.stdout)
        return 2
    try:
        code = args.func(args, ctx)
        ctx.stdout.flush()
        return int(code or 0)
    except EngosError as exc:
        if args.debug:
            raise
        err.write(f"eng: {exc}\n")
        return exc.exit_code
    except EndOfInput:
        err.write("eng: input ended before the command was finished\n")
        return 1
    except KeyboardInterrupt:
        err.write("\neng: interrupted\n")
        return 130
    except BrokenPipeError:
        # e.g. 'eng search x | head': not an error. Point stdout at /dev/null so that the
        # interpreter's final flush does not raise again.
        if stdout is None:
            os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        return 0
    finally:
        ctx.close()
