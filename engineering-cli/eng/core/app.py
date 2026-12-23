"""The application context: one object that carries everything a core function needs.

Instead of module-level globals (a database handle, a "current repository"), every core
function takes an :class:`App`. Tests build one per temporary directory, the CLI builds one per
invocation, the web app builds one per request or per process - nothing is shared implicitly.
"""
from __future__ import annotations

import json
import os
import sqlite3
from dataclasses import dataclass, field
from datetime import date, datetime, timezone
from pathlib import Path
from typing import Any, Callable, Mapping

from . import db
from .errors import RepoNotFoundError
from .paths import UserDirs, find_repo_root, user_dirs

#: Settings and their defaults. ``config.json`` may override any of them; unknown keys are kept.
DEFAULT_CONFIG: dict[str, Any] = {
    "new_cards_per_day": 15,       # flashcards introduced per day (SRS workload control)
    "reviews_per_day": 120,        # scheduled reviews shown per day
    "quiz_pass_percent": 80,       # a full quiz attempt at or above this counts as passed
    "backup_keep_last": 10,        # rotation: newest N backups always kept
    "backup_keep_monthly": 12,     # rotation: newest backup of each of the last N months kept
    "lane": None,                  # optional override of the suggested chapter order
}


def utc_now() -> datetime:
    return datetime.now(timezone.utc)


def to_iso(moment: datetime) -> str:
    """UTC ISO-8601 with second precision and a ``Z`` suffix - the timestamp format of the DB."""
    return moment.astimezone(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def parse_iso(text: str) -> datetime:
    """Parse a timestamp written by :func:`to_iso` (also accepts ``+00:00`` offsets)."""
    cleaned = text.strip()
    if cleaned.endswith("Z"):
        cleaned = cleaned[:-1] + "+00:00"
    moment = datetime.fromisoformat(cleaned)
    if moment.tzinfo is None:
        moment = moment.replace(tzinfo=timezone.utc)
    return moment


def _clock_from_env(environ: Mapping[str, str]) -> Callable[[], datetime]:
    """``ENGOS_NOW`` freezes the clock (tests, reproducible demos); otherwise real time."""
    frozen = environ.get("ENGOS_NOW")
    if not frozen:
        return utc_now
    moment = parse_iso(frozen)
    return lambda: moment


def load_config(path: Path) -> tuple[dict[str, Any], str | None]:
    """Read ``config.json`` over the defaults.

    Returns ``(config, problem)``. A malformed file is never overwritten or deleted: defaults
    are used and the problem text is returned so the caller can tell the user.
    """
    config = dict(DEFAULT_CONFIG)
    if not path.is_file():
        return config, None
    try:
        loaded = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        return config, f"{path} is not valid JSON ({exc}); using default settings until it is fixed"
    if not isinstance(loaded, dict):
        return config, f"{path} must contain a JSON object; using default settings"
    config.update(loaded)
    return config, None


@dataclass
class App:
    """Everything needed to read content and read/write user state.

    ``root`` may be ``None`` when no repository was found; functions that need content call
    :meth:`require_root` and the user gets an actionable message instead of a traceback.
    """

    dirs: UserDirs
    conn: sqlite3.Connection
    root: Path | None
    config: dict[str, Any] = field(default_factory=lambda: dict(DEFAULT_CONFIG))
    clock: Callable[[], datetime] = utc_now
    config_problem: str | None = None
    root_problem: str | None = None

    # -- time -----------------------------------------------------------------------
    def now(self) -> datetime:
        """Current time, timezone-aware UTC."""
        moment = self.clock()
        return moment if moment.tzinfo else moment.replace(tzinfo=timezone.utc)

    def now_iso(self) -> str:
        return to_iso(self.now())

    def today(self) -> date:
        """Today's calendar date in the machine's local timezone (what "due today" means)."""
        return self.now().astimezone().date()

    def today_iso(self) -> str:
        return self.today().isoformat()

    # -- content --------------------------------------------------------------------
    def require_root(self) -> Path:
        if self.root is None:
            raise RepoNotFoundError(self.root_problem or "The Engineering OS repository was not found.")
        return self.root

    def abspath(self, relative: str) -> Path:
        """Absolute path of a repository-relative POSIX path stored in the index."""
        return self.require_root() / relative

    # -- settings -------------------------------------------------------------------
    def setting(self, key: str) -> Any:
        return self.config.get(key, DEFAULT_CONFIG.get(key))

    def int_setting(self, key: str) -> int:
        """An integer setting; a non-numeric value in config.json falls back to the default."""
        try:
            return int(self.setting(key))
        except (TypeError, ValueError):
            return int(DEFAULT_CONFIG[key])

    # -- lifecycle ------------------------------------------------------------------
    def close(self) -> None:
        self.conn.close()

    def __enter__(self) -> "App":
        return self

    def __exit__(self, *exc_info: object) -> None:
        self.close()


def open_app(root: Path | str | None = None, home: Path | str | None = None,
             environ: Mapping[str, str] | None = None,
             clock: Callable[[], datetime] | None = None) -> App:
    """Open (creating if necessary) the user data directory and database.

    ``root``/``home`` override discovery; otherwise ``$ENGOS_ROOT`` / ``$ENGOS_HOME`` and the
    rules in :mod:`eng.core.paths` apply. A missing repository is not an error here - backup,
    export or career commands must keep working without it.
    """
    env = os.environ if environ is None else environ
    dirs = user_dirs(env, Path(home) if home is not None else None).ensure()
    resolved_root: Path | None = None
    root_problem: str | None = None
    try:
        if root is not None:
            resolved_root = find_repo_root(environ={"ENGOS_ROOT": str(root)})
        else:
            resolved_root = find_repo_root(environ=env)
    except RepoNotFoundError as exc:
        root_problem = str(exc)
    conn = db.open_database(dirs.db_path, dirs.backups)
    config, config_problem = load_config(dirs.config_path)
    return App(dirs=dirs, conn=conn, root=resolved_root, config=config,
               clock=clock or _clock_from_env(env), config_problem=config_problem,
               root_problem=root_problem)
