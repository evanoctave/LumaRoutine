"""Exception types shared by the core.

Every error a user can cause carries a message that says what to do next; the CLI prints
``str(exc)`` and maps the class to an exit code, so core code never calls ``sys.exit``.
"""
from __future__ import annotations


class EngosError(Exception):
    """Base class: an expected, user-facing failure (not a bug)."""

    exit_code = 1


class RepoNotFoundError(EngosError):
    """The content repository could not be located."""

    exit_code = 3


class NotFoundError(EngosError):
    """An id (chapter, quiz, challenge, backup, …) does not exist."""

    exit_code = 2


class ContentError(EngosError):
    """A content file exists but cannot be used (malformed manifest, missing command, …)."""

    exit_code = 1


class StateError(EngosError):
    """The requested action is not allowed in the current state (e.g. solution still locked)."""

    exit_code = 1


class MissingToolsError(EngosError):
    """Executables listed in a manifest's ``requires`` are not on PATH."""

    exit_code = 3

    def __init__(self, tools: list[str]):
        self.tools = list(tools)
        super().__init__(
            "missing tools on PATH: " + ", ".join(tools)
            + ". Install them (see the item's README) and run the command again."
        )


class ConfirmationRequired(EngosError):
    """A destructive operation was requested without explicit confirmation.

    Core functions that could destroy user data take ``confirm: bool`` and raise this when it
    is false, so no caller (CLI, web app, script) can overwrite data by accident.
    """

    exit_code = 2


class DatabaseError(EngosError):
    """The user database is unusable (newer schema than this program, corruption, …)."""

    exit_code = 3
