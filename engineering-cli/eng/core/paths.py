"""Locate the content repository and the per-user data directory.

The repository is the (read-only) content database; everything the user produces lives outside
it so that ``git pull`` can never destroy progress and progress can never be committed by
accident. Both locations are resolved here and nowhere else.
"""
from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path
from typing import Mapping

from .errors import RepoNotFoundError

#: A directory is the repository root if and only if it contains this file.
ROOT_MARKER = Path("docs") / "CONVENTIONS.md"
DEFAULT_HOME_NAME = ".engineering-os"


def is_repo_root(path: Path) -> bool:
    """True when ``path`` contains the marker file that defines the repository root."""
    try:
        return (path / ROOT_MARKER).is_file()
    except OSError:
        return False


def find_repo_root(start: Path | None = None, environ: Mapping[str, str] | None = None) -> Path:
    """Return the repository root.

    Order: ``$ENGOS_ROOT`` (an error if set but wrong - a silent fallback would make the tool
    read a different repository than the one the user named), then the nearest ancestor of
    ``start`` (default: the current directory), then the location of this installed package
    (covers ``pip install -e`` inside the repository).
    """
    env = os.environ if environ is None else environ
    explicit = env.get("ENGOS_ROOT")
    if explicit:
        root = Path(explicit).expanduser().resolve()
        if not is_repo_root(root):
            raise RepoNotFoundError(
                f"ENGOS_ROOT is set to {root}, but {ROOT_MARKER} was not found there. "
                "Point ENGOS_ROOT at the engineering-os checkout or unset it."
            )
        return root
    here = (start or Path.cwd()).resolve()
    for candidate in (here, *here.parents):
        if is_repo_root(candidate):
            return candidate
    package_dir = Path(__file__).resolve()
    for candidate in package_dir.parents:
        if is_repo_root(candidate):
            return candidate
    raise RepoNotFoundError(
        "Cannot find the Engineering OS repository (looked for docs/CONVENTIONS.md above "
        f"{here} and above the installed package). Run the command inside the repository or "
        "set ENGOS_ROOT=/path/to/engineering-os."
    )


@dataclass(frozen=True)
class UserDirs:
    """Paths inside the user data directory (``$ENGOS_HOME``, default ``~/.engineering-os``)."""

    home: Path

    @property
    def db_path(self) -> Path:
        return self.home / "engos.db"

    @property
    def workspaces(self) -> Path:
        return self.home / "workspaces"

    @property
    def backups(self) -> Path:
        return self.home / "backups"

    @property
    def config_path(self) -> Path:
        return self.home / "config.json"

    def ensure(self) -> "UserDirs":
        """Create the directories (owner-only: they hold private career notes)."""
        for d in (self.home, self.workspaces, self.backups):
            d.mkdir(parents=True, exist_ok=True)
        try:
            os.chmod(self.home, 0o700)
        except OSError:
            pass  # e.g. a filesystem without POSIX permissions; not worth failing for
        return self


def user_dirs(environ: Mapping[str, str] | None = None, home: Path | None = None) -> UserDirs:
    """Resolve the user data directory without creating it."""
    if home is not None:
        return UserDirs(Path(home).expanduser().resolve())
    env = os.environ if environ is None else environ
    explicit = env.get("ENGOS_HOME")
    if explicit:
        return UserDirs(Path(explicit).expanduser().resolve())
    return UserDirs(Path.home() / DEFAULT_HOME_NAME)
