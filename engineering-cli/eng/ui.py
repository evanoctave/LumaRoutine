"""Terminal input/output for commands.

Commands never touch ``sys.stdin``/``sys.stdout`` directly: they receive a :class:`Context`.
That is what lets the tests drive every interactive command with scripted input, and it is the
single place that decides about colour, paging and JSON.
"""
from __future__ import annotations

import json
import os
import pydoc
import shutil
from dataclasses import dataclass, field
from pathlib import Path
from typing import IO, Any, Callable, Sequence

from .core.app import App, open_app

_STYLES = {"bold": "1", "dim": "2", "red": "31", "green": "32", "yellow": "33", "cyan": "36"}


class EndOfInput(Exception):
    """stdin was closed while a command was waiting for an answer."""


def _is_tty(stream: Any) -> bool:
    try:
        return bool(stream.isatty())
    except (AttributeError, ValueError):
        return False


@dataclass
class Context:
    """What a command handler gets besides its parsed arguments."""

    stdin: IO[str]
    stdout: IO[str]
    stderr: IO[str]
    root: Path | None = None
    home: Path | None = None
    no_color: bool = False
    #: With --json, prompts and progress go to stderr so stdout holds exactly one JSON document.
    json_mode: bool = False
    _app: App | None = field(default=None, repr=False)

    # -- application ---------------------------------------------------------------
    @property
    def app(self) -> App:
        """The opened :class:`App`; created on first use so ``--help`` never touches the disk."""
        if self._app is None:
            self._app = open_app(self.root, self.home)
            if self._app.config_problem:
                self.warn(self._app.config_problem)
        return self._app

    def close(self) -> None:
        if self._app is not None:
            self._app.close()
            self._app = None

    # -- output --------------------------------------------------------------------
    @property
    def out(self) -> IO[str]:
        return self.stderr if self.json_mode else self.stdout

    @property
    def color(self) -> bool:
        return _is_tty(self.out) and not self.no_color and "NO_COLOR" not in os.environ \
            and os.environ.get("TERM") != "dumb"

    def style(self, text: str, *styles: str) -> str:
        if not self.color or not styles:
            return text
        return f"\x1b[{';'.join(_STYLES[s] for s in styles)}m{text}\x1b[0m"

    def print(self, text: str = "", *styles: str) -> None:
        self.out.write(self.style(text, *styles) + "\n")

    def heading(self, text: str) -> None:
        self.print(text, "bold")

    def warn(self, text: str) -> None:
        self.stderr.write(f"warning: {text}\n")

    def emit_json(self, value: Any) -> None:
        self.stdout.write(json.dumps(value, indent=2, ensure_ascii=False, default=str) + "\n")

    def table(self, rows: Sequence[Sequence[Any]], header: Sequence[str] | None = None, indent: str = "  ") -> None:
        """Left-aligned columns; the last one is cut to the terminal width (never when piped)."""
        cells = [["" if c is None else " ".join(str(c).split()) for c in row] for row in rows]
        everything = ([list(header)] if header else []) + cells
        if not everything:
            return
        widths = [max(len(row[i]) for row in everything) for i in range(len(everything[0]))]
        limit = shutil.get_terminal_size((100, 24)).columns if _is_tty(self.out) else None
        for number, row in enumerate(everything):
            line = indent + "  ".join(cell.ljust(width) for cell, width in zip(row, widths)).rstrip()
            if limit and len(line) > limit:
                line = line[: limit - 1] + "…"
            self.print(line, *(["dim"] if header and number == 0 else []))

    def page(self, text: str) -> None:
        """Show long text in ``$PAGER`` on a terminal, print it otherwise."""
        if not self.json_mode and _is_tty(self.stdin) and _is_tty(self.stdout):
            pydoc.pager(text)
        else:
            self.out.write(text if text.endswith("\n") else text + "\n")

    # -- input ---------------------------------------------------------------------
    def ask(self, prompt: str) -> str:
        """Prompt and read one line; raises :class:`EndOfInput` when stdin is exhausted."""
        self.out.write(prompt)
        self.out.flush()
        line = self.stdin.readline()
        if line == "":
            self.out.write("\n")
            raise EndOfInput
        return line.rstrip("\r\n").strip()

    def ask_valid(self, prompt: str, parse: Callable[[str], Any]) -> Any:
        """Ask until ``parse`` accepts the answer (it raises ``ValueError`` with the reason)."""
        while True:
            try:
                return parse(self.ask(prompt))
            except ValueError as exc:
                self.print(f"  {exc}", "yellow")

    def confirm(self, question: str, assume_yes: bool = False) -> bool:
        """Yes/no question, default no. End of input counts as no: silence never destroys data."""
        if assume_yes:
            return True
        try:
            return self.ask(f"{question} [y/N] ").lower() in ("y", "yes")
        except EndOfInput:
            return False


def bar(done: float, total: float, width: int = 20) -> str:
    """ASCII progress bar; empty when there is nothing to measure."""
    filled = int(width * done / total) if total else 0
    return "[" + "#" * min(width, filled) + "-" * (width - min(width, filled)) + "]"
