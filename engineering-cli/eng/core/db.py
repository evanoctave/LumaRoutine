"""SQLite connection management, schema and forward migrations for the user database.

One file, ``$ENGOS_HOME/engos.db``, holds two families of tables:

* **user state** (everything in :data:`USER_TABLES`) - created and changed only by the numbered
  migrations below. It is irreplaceable, so a snapshot is written before any migration runs.
* **the content index** (``idx_*``) - a rebuildable cache owned by :mod:`eng.core.content`;
  it is never migrated, only dropped and rebuilt.

User tables refer to content by its string id and deliberately have **no foreign keys into the
index**: history must survive a chapter being renamed, removed or not yet indexed.

Conventions: timestamps (``*_at``, ``ts``) are UTC ISO-8601 text ``YYYY-MM-DDTHH:MM:SSZ``;
calendar days (``day``, ``due``, ``*_on``, ``*_date``) are local-date text ``YYYY-MM-DD``;
booleans are 0/1 integers; structured values are JSON text. docs/DATA_MODEL.md documents every
column and must be updated together with this file.
"""
from __future__ import annotations

import contextlib
import sqlite3
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Iterable, Iterator, Sequence

from .errors import DatabaseError

# --------------------------------------------------------------------------- migrations
# Each entry upgrades the schema from (index) to (index + 1). Never edit a released migration:
# add a new one. Statements run inside one transaction together with the user_version bump, so
# a failed migration leaves the database exactly as it was.

_MIGRATION_1 = [
    """CREATE TABLE meta (
        key   TEXT PRIMARY KEY,
        value TEXT NOT NULL
    )""",
    """CREATE TABLE events (
        id     INTEGER PRIMARY KEY,
        ts     TEXT NOT NULL,
        day    TEXT NOT NULL,
        kind   TEXT NOT NULL,
        ref_id TEXT,
        detail TEXT NOT NULL DEFAULT '{}'
    )""",
    "CREATE INDEX events_day ON events(day)",
    "CREATE INDEX events_kind_ref ON events(kind, ref_id)",
    """CREATE TABLE chapter_progress (
        chapter_id  TEXT PRIMARY KEY,
        status      TEXT NOT NULL CHECK (status IN ('unread','reading','read')),
        started_at  TEXT,
        finished_at TEXT,
        updated_at  TEXT NOT NULL
    )""",
    """CREATE TABLE exercise_progress (
        chapter_id   TEXT NOT NULL,
        exercise_key TEXT NOT NULL,
        done         INTEGER NOT NULL CHECK (done IN (0,1)),
        updated_at   TEXT NOT NULL,
        PRIMARY KEY (chapter_id, exercise_key)
    )""",
    """CREATE TABLE quiz_attempts (
        id          INTEGER PRIMARY KEY,
        quiz_id     TEXT NOT NULL,
        source_id   TEXT,
        mode        TEXT NOT NULL CHECK (mode IN ('full','subset','retry-wrong','assessment')),
        seed        INTEGER,
        started_at  TEXT NOT NULL,
        finished_at TEXT NOT NULL,
        day         TEXT NOT NULL,
        quiz_size   INTEGER NOT NULL,
        total       INTEGER NOT NULL,
        answered    INTEGER NOT NULL,
        correct     INTEGER NOT NULL,
        score_pct   REAL NOT NULL
    )""",
    "CREATE INDEX quiz_attempts_quiz ON quiz_attempts(quiz_id)",
    "CREATE INDEX quiz_attempts_source ON quiz_attempts(source_id)",
    """CREATE TABLE quiz_answers (
        attempt_id  INTEGER NOT NULL REFERENCES quiz_attempts(id) ON DELETE CASCADE,
        position    INTEGER NOT NULL,
        question_id TEXT NOT NULL,
        given       TEXT,
        correct     INTEGER NOT NULL CHECK (correct IN (0,1)),
        PRIMARY KEY (attempt_id, position)
    )""",
    """CREATE TABLE srs_cards (
        deck_id           TEXT NOT NULL,
        card_id           TEXT NOT NULL,
        source_id         TEXT,
        ease              REAL NOT NULL,
        interval_days     INTEGER NOT NULL,
        repetitions       INTEGER NOT NULL,
        lapses            INTEGER NOT NULL,
        due               TEXT NOT NULL,
        introduced_day    TEXT NOT NULL,
        last_reviewed_day TEXT,
        last_grade        INTEGER,
        suspended         INTEGER NOT NULL DEFAULT 0 CHECK (suspended IN (0,1)),
        PRIMARY KEY (deck_id, card_id)
    )""",
    "CREATE INDEX srs_cards_due ON srs_cards(due)",
    """CREATE TABLE srs_reviews (
        id            INTEGER PRIMARY KEY,
        deck_id       TEXT NOT NULL,
        card_id       TEXT NOT NULL,
        ts            TEXT NOT NULL,
        day           TEXT NOT NULL,
        grade         INTEGER NOT NULL CHECK (grade BETWEEN 0 AND 5),
        was_new       INTEGER NOT NULL CHECK (was_new IN (0,1)),
        prev_interval INTEGER NOT NULL,
        new_interval  INTEGER NOT NULL,
        prev_ease     REAL NOT NULL,
        new_ease      REAL NOT NULL
    )""",
    "CREATE INDEX srs_reviews_day ON srs_reviews(day)",
    "CREATE INDEX srs_reviews_card ON srs_reviews(deck_id, card_id)",
    """CREATE TABLE work_items (
        item_id            TEXT PRIMARY KEY,
        item_kind          TEXT NOT NULL CHECK (item_kind IN ('challenge','lab')),
        workspace          TEXT NOT NULL,
        status             TEXT NOT NULL CHECK (status IN ('started','solved','gave_up')),
        started_at         TEXT NOT NULL,
        solved_at          TEXT,
        gave_up_at         TEXT,
        hints_revealed     INTEGER NOT NULL DEFAULT 0,
        hints_at_solve     INTEGER,
        solution_viewed_at TEXT,
        reset_count        INTEGER NOT NULL DEFAULT 0
    )""",
    """CREATE TABLE test_runs (
        id         INTEGER PRIMARY KEY,
        item_id    TEXT NOT NULL,
        ts         TEXT NOT NULL,
        command    TEXT NOT NULL,
        exit_code  INTEGER NOT NULL,
        passed     INTEGER NOT NULL CHECK (passed IN (0,1)),
        timed_out  INTEGER NOT NULL CHECK (timed_out IN (0,1)),
        tampered   INTEGER NOT NULL DEFAULT 0 CHECK (tampered IN (0,1)),
        duration_s REAL NOT NULL,
        output     TEXT NOT NULL
    )""",
    "CREATE INDEX test_runs_item ON test_runs(item_id)",
    """CREATE TABLE lab_completions (
        id                   INTEGER PRIMARY KEY,
        lab_id               TEXT NOT NULL,
        ts                   TEXT NOT NULL,
        day                  TEXT NOT NULL,
        note                 TEXT NOT NULL DEFAULT '',
        physically_validated INTEGER NOT NULL CHECK (physically_validated IN (0,1)),
        statement            TEXT NOT NULL,
        tests_passed         INTEGER CHECK (tests_passed IN (0,1))
    )""",
    "CREATE INDEX lab_completions_lab ON lab_completions(lab_id)",
]

_MIGRATION_2 = [
    """CREATE TABLE assessment_attempts (
        id                 INTEGER PRIMARY KEY,
        assessment_id      TEXT NOT NULL,
        started_at         TEXT NOT NULL,
        deadline_at        TEXT NOT NULL,
        finished_at        TEXT,
        status             TEXT NOT NULL CHECK (status IN ('in_progress','finished','abandoned')),
        time_limit_minutes INTEGER NOT NULL,
        passing_score      REAL NOT NULL,
        score              REAL,
        within_time        INTEGER CHECK (within_time IN (0,1)),
        passed             INTEGER CHECK (passed IN (0,1))
    )""",
    "CREATE INDEX assessment_attempts_assessment ON assessment_attempts(assessment_id)",
    """CREATE TABLE assessment_parts (
        attempt_id INTEGER NOT NULL REFERENCES assessment_attempts(id) ON DELETE CASCADE,
        part_index INTEGER NOT NULL,
        kind       TEXT NOT NULL,
        weight     REAL NOT NULL,
        score_pct  REAL NOT NULL,
        detail     TEXT NOT NULL DEFAULT '{}',
        graded_at  TEXT NOT NULL,
        PRIMARY KEY (attempt_id, part_index)
    )""",
    # A quiz taken as part of an assessment points back at the attempt it belongs to.
    "ALTER TABLE quiz_attempts ADD COLUMN assessment_attempt_id INTEGER",
    """CREATE TABLE interview_sessions (
        id                 INTEGER PRIMARY KEY,
        started_at         TEXT NOT NULL,
        finished_at        TEXT,
        status             TEXT NOT NULL CHECK (status IN ('in_progress','finished','abandoned')),
        time_limit_minutes INTEGER,
        spec               TEXT NOT NULL DEFAULT '{}',
        question_ids       TEXT NOT NULL DEFAULT '[]'
    )""",
    """CREATE TABLE interview_practice (
        id               INTEGER PRIMARY KEY,
        question_id      TEXT NOT NULL,
        bank_id          TEXT,
        category         TEXT,
        ts               TEXT NOT NULL,
        day              TEXT NOT NULL,
        key_points_total INTEGER NOT NULL,
        key_points_hit   INTEGER NOT NULL,
        hit_indexes      TEXT NOT NULL DEFAULT '[]',
        self_grade       INTEGER CHECK (self_grade BETWEEN 0 AND 5),
        seconds          INTEGER,
        note             TEXT NOT NULL DEFAULT '',
        session_id       INTEGER REFERENCES interview_sessions(id) ON DELETE SET NULL
    )""",
    "CREATE INDEX interview_practice_question ON interview_practice(question_id)",
    "CREATE INDEX interview_practice_category ON interview_practice(category)",
]

_MIGRATION_3 = [
    """CREATE TABLE projects (
        id          INTEGER PRIMARY KEY,
        name        TEXT NOT NULL UNIQUE,
        description TEXT NOT NULL DEFAULT '',
        status      TEXT NOT NULL CHECK (status IN ('idea','active','paused','done','dropped')),
        repo_path   TEXT,
        repo_url    TEXT,
        started_on  TEXT,
        target_date TEXT,
        finished_on TEXT,
        created_at  TEXT NOT NULL,
        updated_at  TEXT NOT NULL
    )""",
    """CREATE TABLE milestones (
        id         INTEGER PRIMARY KEY,
        project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
        title      TEXT NOT NULL,
        due_date   TEXT,
        status     TEXT NOT NULL CHECK (status IN ('open','done','dropped')),
        done_on    TEXT,
        position   INTEGER NOT NULL DEFAULT 0
    )""",
    "CREATE INDEX milestones_project ON milestones(project_id)",
    """CREATE TABLE tasks (
        id           INTEGER PRIMARY KEY,
        project_id   INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
        milestone_id INTEGER REFERENCES milestones(id) ON DELETE SET NULL,
        title        TEXT NOT NULL,
        status       TEXT NOT NULL CHECK (status IN ('todo','doing','done','dropped')),
        priority     INTEGER NOT NULL DEFAULT 2 CHECK (priority BETWEEN 1 AND 3),
        due_date     TEXT,
        notes        TEXT NOT NULL DEFAULT '',
        created_at   TEXT NOT NULL,
        done_at      TEXT
    )""",
    "CREATE INDEX tasks_project ON tasks(project_id)",
    """CREATE TABLE time_log (
        id         INTEGER PRIMARY KEY,
        project_id INTEGER REFERENCES projects(id) ON DELETE SET NULL,
        task_id    INTEGER REFERENCES tasks(id) ON DELETE SET NULL,
        ref_id     TEXT,
        day        TEXT NOT NULL,
        minutes    INTEGER NOT NULL CHECK (minutes > 0),
        note       TEXT NOT NULL DEFAULT '',
        ts         TEXT NOT NULL
    )""",
    "CREATE INDEX time_log_day ON time_log(day)",
    """CREATE TABLE applications (
        id         INTEGER PRIMARY KEY,
        company    TEXT NOT NULL,
        role       TEXT NOT NULL,
        link       TEXT,
        status     TEXT NOT NULL CHECK (status IN ('planned','applied','online-assessment',
                                                   'interview','offer','rejected','withdrawn')),
        notes      TEXT NOT NULL DEFAULT '',
        created_at TEXT NOT NULL,
        updated_at TEXT NOT NULL
    )""",
    """CREATE TABLE application_status_history (
        id             INTEGER PRIMARY KEY,
        application_id INTEGER NOT NULL REFERENCES applications(id) ON DELETE CASCADE,
        status         TEXT NOT NULL,
        date           TEXT NOT NULL,
        note           TEXT NOT NULL DEFAULT ''
    )""",
    "CREATE INDEX application_history_app ON application_status_history(application_id)",
    """CREATE TABLE contacts (
        id              INTEGER PRIMARY KEY,
        name            TEXT NOT NULL,
        company         TEXT,
        role            TEXT,
        link            TEXT,
        notes           TEXT NOT NULL DEFAULT '',
        last_contact_on TEXT,
        application_id  INTEGER REFERENCES applications(id) ON DELETE SET NULL,
        created_at      TEXT NOT NULL
    )""",
    """CREATE TABLE accomplishments (
        id             INTEGER PRIMARY KEY,
        date           TEXT NOT NULL,
        title          TEXT NOT NULL,
        situation      TEXT NOT NULL DEFAULT '',
        action         TEXT NOT NULL DEFAULT '',
        result         TEXT NOT NULL DEFAULT '',
        metric_name    TEXT,
        metric_value   TEXT,
        metric_unit    TEXT,
        evidence       TEXT,
        tags           TEXT NOT NULL DEFAULT '[]',
        verified_by_me INTEGER NOT NULL DEFAULT 0 CHECK (verified_by_me IN (0,1)),
        created_at     TEXT NOT NULL,
        updated_at     TEXT NOT NULL
    )""",
]

MIGRATIONS: list[tuple[str, list[str]]] = [
    ("learning state: events, chapters, quizzes, spaced repetition, challenges, labs", _MIGRATION_1),
    ("assessments and interview practice", _MIGRATION_2),
    ("projects, time log and career tracking", _MIGRATION_3),
]
LATEST_VERSION = len(MIGRATIONS)

#: Every user-state table, parents before children (the order export/import relies on).
USER_TABLES: tuple[str, ...] = (
    "meta", "events", "chapter_progress", "exercise_progress", "quiz_attempts", "quiz_answers",
    "srs_cards", "srs_reviews", "work_items", "test_runs", "lab_completions",
    "assessment_attempts", "assessment_parts", "interview_sessions", "interview_practice",
    "projects", "milestones", "tasks", "time_log", "applications",
    "application_status_history", "contacts", "accomplishments",
)


# --------------------------------------------------------------------------- connections
def connect(path: Path | str) -> sqlite3.Connection:
    """Open a connection with the settings every caller relies on.

    Autocommit mode (``isolation_level=None``) plus explicit :func:`transaction` blocks: the
    sqlite3 module's implicit transactions hide where a write is actually committed.
    """
    conn = sqlite3.connect(str(path), timeout=10.0, isolation_level=None)
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA foreign_keys = ON")
    conn.execute("PRAGMA busy_timeout = 10000")
    if str(path) != ":memory:":
        # WAL lets the web app read while the CLI writes. Ignore failure (read-only media).
        with contextlib.suppress(sqlite3.DatabaseError):
            conn.execute("PRAGMA journal_mode = WAL")
            conn.execute("PRAGMA synchronous = NORMAL")
    return conn


def schema_version(conn: sqlite3.Connection) -> int:
    """The ``PRAGMA user_version`` of the database (0 = empty/new)."""
    return int(conn.execute("PRAGMA user_version").fetchone()[0])


def snapshot(conn: sqlite3.Connection, dest: Path) -> Path:
    """Write a consistent copy of the live database to ``dest`` with the SQLite backup API.

    Copying the file would miss pages still in the WAL and can capture a half-written state.
    """
    dest.parent.mkdir(parents=True, exist_ok=True)
    target = sqlite3.connect(str(dest))
    try:
        conn.backup(target)
    finally:
        target.close()
    return dest


def migrate(conn: sqlite3.Connection, backups_dir: Path | None = None,
            target: int | None = None) -> list[int]:
    """Apply pending migrations and return the versions that were applied.

    Before touching a database that already holds data, a snapshot named
    ``pre-migration-v<old>-<utc timestamp>.sqlite3`` is written to ``backups_dir``.
    ``target`` exists for tests that need to build an old-version database.
    """
    current = schema_version(conn)
    goal = LATEST_VERSION if target is None else target
    if current > LATEST_VERSION:
        raise DatabaseError(
            f"The database was written by a newer version of this program (schema {current}, "
            f"this program understands up to {LATEST_VERSION}). Upgrade engos-cli (git pull, "
            "then pip install -e engineering-cli); your data has not been modified."
        )
    if current >= goal:
        return []
    if current > 0 and backups_dir is not None:
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
        snapshot(conn, Path(backups_dir) / f"pre-migration-v{current}-{stamp}.sqlite3")
    applied: list[int] = []
    for version in range(current + 1, goal + 1):
        _description, statements = MIGRATIONS[version - 1]
        conn.execute("BEGIN IMMEDIATE")
        try:
            for statement in statements:
                conn.execute(statement)
            conn.execute(f"PRAGMA user_version = {version}")
            conn.execute("COMMIT")
        except BaseException:
            conn.execute("ROLLBACK")
            raise
        applied.append(version)
    return applied


def open_database(path: Path | str, backups_dir: Path | None = None) -> sqlite3.Connection:
    """Connect and bring the schema up to date. The one entry point used by :class:`App`."""
    try:
        conn = connect(path)
        migrate(conn, backups_dir)
    except sqlite3.DatabaseError as exc:
        raise DatabaseError(
            f"Cannot open the database {path}: {exc}. If the file is damaged, restore the "
            "latest backup (eng backup list / eng backup restore) or move the file aside."
        ) from exc
    return conn


# --------------------------------------------------------------------------- helpers
@contextlib.contextmanager
def transaction(conn: sqlite3.Connection) -> Iterator[sqlite3.Connection]:
    """Run a block atomically; nests via savepoints so helpers can be composed freely."""
    if conn.in_transaction:
        conn.execute("SAVEPOINT engos_nested")
        try:
            yield conn
        except BaseException:
            conn.execute("ROLLBACK TO engos_nested")
            conn.execute("RELEASE engos_nested")
            raise
        else:
            conn.execute("RELEASE engos_nested")
        return
    conn.execute("BEGIN IMMEDIATE")
    try:
        yield conn
    except BaseException:
        conn.execute("ROLLBACK")
        raise
    else:
        conn.execute("COMMIT")


def query_all(conn: sqlite3.Connection, sql: str, params: Sequence[Any] = ()) -> list[dict[str, Any]]:
    """Run a SELECT and return plain dicts (JSON-friendly, safe to hand to templates)."""
    return [dict(row) for row in conn.execute(sql, params).fetchall()]


def query_one(conn: sqlite3.Connection, sql: str, params: Sequence[Any] = ()) -> dict[str, Any] | None:
    """First row of a SELECT as a dict, or ``None``."""
    row = conn.execute(sql, params).fetchone()
    return dict(row) if row is not None else None


def scalar(conn: sqlite3.Connection, sql: str, params: Sequence[Any] = (), default: Any = None) -> Any:
    """First column of the first row, or ``default``."""
    row = conn.execute(sql, params).fetchone()
    return default if row is None or row[0] is None else row[0]


def insert(conn: sqlite3.Connection, table: str, values: dict[str, Any]) -> int:
    """INSERT one row from a dict and return its rowid. Table/column names come from code only."""
    columns = ", ".join(values)
    marks = ", ".join("?" for _ in values)
    cur = conn.execute(f"INSERT INTO {table} ({columns}) VALUES ({marks})", tuple(values.values()))
    return int(cur.lastrowid or 0)


def update(conn: sqlite3.Connection, table: str, values: dict[str, Any], where: str,
           params: Iterable[Any] = ()) -> int:
    """UPDATE rows from a dict; returns the number of rows changed."""
    assignments = ", ".join(f"{col} = ?" for col in values)
    cur = conn.execute(f"UPDATE {table} SET {assignments} WHERE {where}",
                       (*values.values(), *params))
    return cur.rowcount


def table_columns(conn: sqlite3.Connection, table: str) -> list[str]:
    """Column names of a table, in declaration order."""
    return [row[1] for row in conn.execute(f"PRAGMA table_info({table})").fetchall()]


def table_exists(conn: sqlite3.Connection, table: str) -> bool:
    return conn.execute("SELECT 1 FROM sqlite_master WHERE type IN ('table','view') AND name = ?",
                        (table,)).fetchone() is not None
