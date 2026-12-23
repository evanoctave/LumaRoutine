"""The content model and indexer.

The repository is the content database; this module scans it (following docs/CONVENTIONS.md),
keeps a cache of what it found in the ``idx_*`` tables and answers questions about it.

Indexing is two-phase:

1. **Per file** (:mod:`eng.core.content_parse`): only files whose ``(mtime_ns, size)`` changed
   are parsed again; their records, flashcards, interview questions and search rows replace
   the old ones.
2. **Cross-file** (:func:`_finalize`): runs only when phase 1 changed something. It rebuilds
   ``idx_items`` / ``idx_links`` / ``idx_problems`` from the cached per-file records: duplicate
   ids, chapter siblings, parts, inherited domains, references and backlinks.

Nothing here raises for bad content. Problems are collected in ``idx_problems`` and returned in
the :class:`IndexReport`; ``eng index`` prints them.
"""
from __future__ import annotations

import difflib
import json
import os
import re
import sqlite3
import time
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath
from typing import Any, Iterable

from . import db
from .app import App
from .content_parse import MANIFEST_KINDS, classify, parse_file, skip_dir
from .errors import NotFoundError

#: Bump when the layout of the idx_* tables or of cached records changes: the cache is dropped
#: and rebuilt on the next run (it is only a cache - no migration needed).
INDEX_FORMAT = 4

KINDS = ("part", "chapter", "note", "quiz", "deck", "bank", "challenge", "lab", "assessment",
         "template", "library", "doc")
_CHAPTER_SHORTHAND_RE = re.compile(r"^(\d+)[.\-](\d+)$")
_MAKE_TEST_RE = re.compile(r"^test\s*:", re.M)


# --------------------------------------------------------------------------- records
@dataclass(frozen=True)
class Item:
    """One indexed piece of content. ``data`` holds the kind-specific fields."""

    id: str
    kind: str
    title: str
    path: str                      # repository-relative, POSIX separators
    domain: str | None = None
    difficulty: int | None = None
    tags: tuple[str, ...] = ()
    source: str | None = None      # id of the chapter/lab/assessment this belongs to
    part: int | None = None        # textbook part number, where applicable
    ordinal: int | None = None     # position inside the part
    data: dict[str, Any] = field(default_factory=dict)

    @property
    def dir(self) -> str:
        """Repository-relative directory of the item."""
        return str(self.data.get("dir") or PurePosixPath(self.path).parent)

    def to_dict(self) -> dict[str, Any]:
        return {"id": self.id, "kind": self.kind, "title": self.title, "path": self.path,
                "domain": self.domain, "difficulty": self.difficulty, "tags": list(self.tags),
                "source": self.source, "part": self.part, "ordinal": self.ordinal,
                "data": self.data}


class Part(Item):
    """A textbook part; ``planned`` lists every chapter of the table of contents."""

    @property
    def number(self) -> int:
        return int(self.part or 0)

    @property
    def planned(self) -> list[dict[str, Any]]:
        return list(self.data.get("planned") or [])


class Chapter(Item):
    """A written textbook chapter and the sibling files found next to it."""

    @property
    def label(self) -> str:
        """Human label such as ``4.04``."""
        if self.part is None or self.ordinal is None:
            return "?"
        return f"{self.part}.{self.ordinal:02d}"

    @property
    def prerequisites(self) -> list[str]:
        return list(self.data.get("prerequisites") or [])

    @property
    def next_ids(self) -> list[str]:
        return list(self.data.get("next") or [])

    @property
    def quiz_id(self) -> str | None:
        return self.data.get("quiz_id")

    @property
    def deck_id(self) -> str | None:
        return self.data.get("deck_id")

    @property
    def bank_id(self) -> str | None:
        return self.data.get("bank_id")

    @property
    def lab_id(self) -> str | None:
        return self.data.get("lab_id")

    @property
    def exercises_path(self) -> str | None:
        return self.data.get("exercises")

    @property
    def lab_path(self) -> str | None:
        return self.data.get("lab_md")

    @property
    def has_solutions(self) -> bool:
        return bool(self.data.get("has_solutions"))


class Note(Item):
    """A knowledge-base note."""

    @property
    def stem(self) -> str:
        return str(self.data.get("stem") or PurePosixPath(self.path).stem)

    @property
    def aliases(self) -> list[str]:
        return list(self.data.get("aliases") or [])


class Workable(Item):
    """Common view of challenges and labs: things that are copied to a workspace and tested."""

    @property
    def commands(self) -> dict[str, str]:
        return dict(self.data.get("commands") or {})

    @property
    def test_command(self) -> str | None:
        return self.commands.get("test")

    @property
    def requires(self) -> list[str]:
        return list(self.data.get("requires") or [])

    @property
    def timeout_seconds(self) -> int:
        try:
            return max(1, int((self.data.get("verify") or {}).get("timeout_seconds", 120)))
        except (TypeError, ValueError):
            return 120

    @property
    def solution_dir(self) -> str:
        return str(self.data.get("solution_dir") or "solution")


class Challenge(Workable):
    @property
    def challenge_kind(self) -> str | None:
        return self.data.get("challenge_kind")

    @property
    def category(self) -> str | None:
        return self.data.get("category")

    @property
    def skills(self) -> list[str]:
        return list(self.data.get("skills") or [])

    @property
    def summary(self) -> str:
        return str(self.data.get("summary") or "")


class Lab(Workable):
    @property
    def track(self) -> str:
        return str(self.data.get("track") or "")

    @property
    def prerequisites(self) -> list[str]:
        return list(self.data.get("prerequisites") or [])


class Assessment(Item):
    @property
    def domains(self) -> list[str]:
        return list(self.data.get("domains") or [])

    @property
    def parts(self) -> list[dict[str, Any]]:
        return list(self.data.get("parts") or [])

    @property
    def time_limit_minutes(self) -> int:
        return int(self.data.get("time_limit_minutes") or 0)

    @property
    def passing_score(self) -> float:
        return float(self.data.get("passing_score") or 70.0)


_CLASSES: dict[str, type[Item]] = {"part": Part, "chapter": Chapter, "note": Note,
                                   "challenge": Challenge, "lab": Lab, "assessment": Assessment}


@dataclass(frozen=True)
class Problem:
    """Something wrong with a content file, reported instead of raised."""

    path: str
    severity: str   # "error" (the file or part of it is unusable) | "warning"
    message: str

    def to_dict(self) -> dict[str, str]:
        return {"path": self.path, "severity": self.severity, "message": self.message}


@dataclass
class IndexReport:
    """Result of :func:`build_index`."""

    counts: dict[str, int]
    problems: list[Problem]
    files_seen: int
    files_parsed: int
    files_removed: int
    seconds: float
    search_mode: str
    rebuilt: bool

    def to_dict(self) -> dict[str, Any]:
        return {"counts": self.counts, "problems": [p.to_dict() for p in self.problems],
                "files_seen": self.files_seen, "files_parsed": self.files_parsed,
                "files_removed": self.files_removed, "seconds": round(self.seconds, 3),
                "search_mode": self.search_mode, "rebuilt": self.rebuilt}


# --------------------------------------------------------------------------- index schema
_IDX_TABLES = ("idx_meta", "idx_files", "idx_items", "idx_cards", "idx_iq", "idx_links",
               "idx_problems", "idx_search")
_IDX_DDL = [
    "CREATE TABLE idx_meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
    """CREATE TABLE idx_files (path TEXT PRIMARY KEY, mtime_ns INTEGER NOT NULL,
        size INTEGER NOT NULL, kind TEXT NOT NULL, records TEXT NOT NULL, problems TEXT NOT NULL)""",
    """CREATE TABLE idx_items (id TEXT PRIMARY KEY, kind TEXT NOT NULL, title TEXT NOT NULL,
        path TEXT NOT NULL, domain TEXT, difficulty INTEGER, part INTEGER, ordinal INTEGER,
        source TEXT, tags TEXT NOT NULL, data TEXT NOT NULL)""",
    "CREATE INDEX idx_items_kind ON idx_items(kind)",
    "CREATE INDEX idx_items_source ON idx_items(source)",
    """CREATE TABLE idx_cards (path TEXT NOT NULL, deck_id TEXT NOT NULL, card_id TEXT NOT NULL,
        position INTEGER NOT NULL, front TEXT NOT NULL, back TEXT NOT NULL, tags TEXT NOT NULL,
        PRIMARY KEY (path, card_id))""",
    "CREATE INDEX idx_cards_deck ON idx_cards(deck_id)",
    """CREATE TABLE idx_iq (path TEXT NOT NULL, id TEXT NOT NULL, bank_id TEXT NOT NULL,
        category TEXT, level TEXT, difficulty INTEGER, tags TEXT NOT NULL, question TEXT NOT NULL,
        n_key_points INTEGER NOT NULL, position INTEGER NOT NULL, PRIMARY KEY (path, id))""",
    "CREATE INDEX idx_iq_id ON idx_iq(id)",
    "CREATE TABLE idx_links (src TEXT NOT NULL, dst TEXT NOT NULL, kind TEXT NOT NULL)",
    "CREATE INDEX idx_links_src ON idx_links(src)",
    "CREATE INDEX idx_links_dst ON idx_links(dst)",
    "CREATE TABLE idx_problems (path TEXT NOT NULL, severity TEXT NOT NULL, message TEXT NOT NULL)",
]
_SEARCH_FTS = ("CREATE VIRTUAL TABLE idx_search USING fts5(doc_id UNINDEXED, item_id UNINDEXED, "
               "kind UNINDEXED, path UNINDEXED, title, headings, body, tokenize = 'unicode61')")
_SEARCH_PLAIN = ["CREATE TABLE idx_search (doc_id TEXT, item_id TEXT, kind TEXT, path TEXT, "
                 "title TEXT, headings TEXT, body TEXT)",
                 "CREATE INDEX idx_search_path ON idx_search(path)"]


def fts5_available(conn: sqlite3.Connection) -> bool:
    """True when this SQLite build has FTS5 (``ENGOS_DISABLE_FTS=1`` forces the fallback)."""
    if os.environ.get("ENGOS_DISABLE_FTS"):
        return False
    try:
        conn.execute("CREATE VIRTUAL TABLE temp.engos_fts_probe USING fts5(x)")
        conn.execute("DROP TABLE temp.engos_fts_probe")
        return True
    except sqlite3.DatabaseError:
        return False


def _meta(conn: sqlite3.Connection, key: str) -> str | None:
    if not db.table_exists(conn, "idx_meta"):
        return None
    return db.scalar(conn, "SELECT value FROM idx_meta WHERE key = ?", (key,))


def search_mode(conn: sqlite3.Connection) -> str:
    """``"fts5"`` or ``"like"`` - how the current index was built."""
    return _meta(conn, "search_mode") or "like"


def _ensure_schema(conn: sqlite3.Connection, root: Path, full: bool) -> bool:
    """Create the idx_* tables; drop and recreate them when they cannot be reused."""
    mode = "fts5" if fts5_available(conn) else "like"
    reusable = (not full and _meta(conn, "format") == str(INDEX_FORMAT)
                and _meta(conn, "root") == str(root) and _meta(conn, "search_mode") == mode
                and all(db.table_exists(conn, t) for t in _IDX_TABLES))
    if reusable:
        return False
    for table in _IDX_TABLES:
        conn.execute(f"DROP TABLE IF EXISTS {table}")
    for statement in _IDX_DDL:
        conn.execute(statement)
    if mode == "fts5":
        conn.execute(_SEARCH_FTS)
    else:
        for statement in _SEARCH_PLAIN:
            conn.execute(statement)
    conn.executemany("INSERT INTO idx_meta (key, value) VALUES (?, ?)",
                     [("format", str(INDEX_FORMAT)), ("root", str(root)), ("search_mode", mode)])
    return True


# --------------------------------------------------------------------------- scanning
def _scan(root: Path) -> dict[str, tuple[int, int, str]]:
    """Walk the repository: ``{relative path: (mtime_ns, size, kind)}`` for indexable files."""
    found: dict[str, tuple[int, int, str]] = {}
    for current, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if not skip_dir(d))
        rel_dir = os.path.relpath(current, root)
        base = () if rel_dir == "." else tuple(rel_dir.split(os.sep))
        for name in filenames:
            if not name.endswith((".md", ".yaml", ".yml")):
                continue
            parts = (*base, name)
            kind = classify(parts)
            if kind is None:
                continue
            try:
                stat = os.stat(os.path.join(current, name))
            except OSError:
                continue  # vanished between listing and stat (content is being written)
            found["/".join(parts)] = (stat.st_mtime_ns, stat.st_size, kind)
    return found


def _store_file(conn: sqlite3.Connection, root: Path, rel: str, stat: tuple[int, int, str]) -> None:
    mtime_ns, size, kind = stat
    parsed = parse_file(root, rel, kind)
    for table in ("idx_search", "idx_cards", "idx_iq"):
        conn.execute(f"DELETE FROM {table} WHERE path = ?", (rel,))
    conn.execute("INSERT OR REPLACE INTO idx_files (path, mtime_ns, size, kind, records, problems) "
                 "VALUES (?, ?, ?, ?, ?, ?)",
                 (rel, mtime_ns, size, kind, json.dumps(parsed.records), json.dumps(parsed.problems)))
    conn.executemany(
        "INSERT OR IGNORE INTO idx_cards (path, deck_id, card_id, position, front, back, tags) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)",
        [(rel, c["deck_id"], c["card_id"], c["position"], c["front"], c["back"], json.dumps(c["tags"]))
         for c in parsed.cards])
    conn.executemany(
        "INSERT OR IGNORE INTO idx_iq (path, id, bank_id, category, level, difficulty, tags, question, "
        "n_key_points, position) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        [(rel, q["id"], q["bank_id"], q["category"], q["level"], q["difficulty"], json.dumps(q["tags"]),
          q["question"], q["n_key_points"], q["position"]) for q in parsed.iq])
    conn.executemany(
        "INSERT INTO idx_search (doc_id, item_id, kind, path, title, headings, body) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)",
        [(s["doc_id"], s["item_id"], s["kind"], rel, s["title"], s["headings"], s["body"])
         for s in parsed.search])


def _remove_file(conn: sqlite3.Connection, rel: str) -> None:
    for table in ("idx_search", "idx_cards", "idx_iq", "idx_files"):
        conn.execute(f"DELETE FROM {table} WHERE path = ?", (rel,))


# --------------------------------------------------------------------------- cross-file phase
def _is_readme(record: dict[str, Any]) -> bool:
    return record["kind"] == "doc" and PurePosixPath(record["path"]).name == "README.md"


def _finalize(conn: sqlite3.Connection, root: Path) -> None:
    """Rebuild items, links and problems from the cached per-file records."""
    problems: list[tuple[str, str, str]] = []
    items: dict[str, dict[str, Any]] = {}
    paths: set[str] = set()
    for row in conn.execute("SELECT path, records, problems FROM idx_files ORDER BY path"):
        paths.add(row["path"])
        for problem in json.loads(row["problems"]):
            problems.append((row["path"], problem["severity"], problem["message"]))
        for record in json.loads(row["records"]):
            record["path"] = row["path"]
            previous = items.get(record["id"])
            if previous is None:
                items[record["id"]] = record
                continue
            # A README that describes a challenge/lab/assessment may reuse that item's id:
            # the manifest owns the id, the README is its description. Not a conflict.
            same_dir = PurePosixPath(previous["path"]).parent == PurePosixPath(record["path"]).parent
            if same_dir and _is_readme(previous) and record["kind"] in MANIFEST_KINDS:
                items[record["id"]] = record
            elif same_dir and _is_readme(record) and previous["kind"] in MANIFEST_KINDS:
                pass
            else:
                problems.append((record["path"], "error",
                                 f"duplicate id {record['id']!r} (already used by {previous['path']}); "
                                 "this file's item is ignored"))

    chapters = {i: r for i, r in items.items() if r["kind"] == "chapter"}
    planned: dict[str, int] = {}
    for record in items.values():
        if record["kind"] == "part":
            for entry in record["data"].get("planned") or []:
                planned[entry["id"]] = record["part"]

    # Parts that have chapters on disk but no entry in the table of contents.
    known_parts = {r["part"] for r in items.values() if r["kind"] == "part"}
    for chapter in chapters.values():
        number = chapter["part"]
        if number is not None and number not in known_parts:
            known_parts.add(number)
            part_dir = chapter["data"].get("part_dir", "")
            title = re.sub(r"^\d+[-_]", "", part_dir).replace("-", " ").strip().capitalize() or f"Part {number}"
            items[f"tb-part-{number}"] = {
                "id": f"tb-part-{number}", "kind": "part", "title": title, "path": f"textbooks/{part_dir}",
                "domain": None, "difficulty": None, "tags": [], "source": None, "part": number,
                "ordinal": number, "data": {"number": number, "title": title, "dir": part_dir, "planned": []}}
    if planned:
        for chapter in chapters.values():
            if chapter["id"] not in planned:
                problems.append((chapter["path"], "warning",
                                 f"chapter id {chapter['id']!r} is not listed in textbooks/TABLE_OF_CONTENTS.md"))

    # Attach the sibling files of each chapter (by directory first, then by `source`).
    chapter_by_dir = {c["data"]["dir"]: c for c in chapters.values()}
    for record in list(items.values()):
        if record["kind"] in ("quiz", "deck", "bank"):
            owner = chapter_by_dir.get(record["data"]["dir"])
            if owner is None and record["source"] in chapters:
                owner = chapters[record["source"]]
            if owner is not None:
                canonical = record["data"]["file"] in ("quiz.yaml", "flashcards.yaml", "interview.yaml")
                key = f"{record['kind']}_id"
                if canonical or key not in owner["data"]:
                    owner["data"][key] = record["id"]
                record["domain"] = record["domain"] or owner["domain"]
                record["part"], record["ordinal"] = owner["part"], owner["ordinal"]
                if record["source"] is None:
                    record["source"] = owner["id"]
    for chapter in chapters.values():
        directory = chapter["data"]["dir"]
        for name, key in (("exercises.md", "exercises"), ("lab.md", "lab_md")):
            if f"{directory}/{name}" in paths:
                chapter["data"][key] = f"{directory}/{name}"
        chapter["data"]["has_solutions"] = (root / directory / "solutions").is_dir()
        if "lab_md" in chapter["data"] and (root / directory / "lab").is_dir():
            # A chapter's practical lab has no manifest; synthesise a lab record so the same
            # start/test/done machinery serves it (skeleton in lab/, reference in solutions/lab/).
            lab_id = f"{chapter['id']}-lab"
            commands: dict[str, str] = {}
            makefile = root / directory / "lab" / "Makefile"
            try:
                if makefile.is_file() and _MAKE_TEST_RE.search(makefile.read_text(encoding="utf-8", errors="replace")):
                    commands = {"build": "make", "test": "make test"}
            except OSError:
                pass
            # lab.md usually carries this very id in its front matter (indexed as a plain doc);
            # the lab record supersedes it. Any other owner of the id keeps it.
            owner = items.get(lab_id)
            if owner is None or owner["path"] == chapter["data"]["lab_md"]:
                chapter["data"]["lab_id"] = lab_id
                items[lab_id] = {
                    "id": lab_id, "kind": "lab", "title": f"Chapter lab: {chapter['title']}",
                    "path": chapter["data"]["lab_md"], "domain": chapter["domain"],
                    "difficulty": chapter["difficulty"], "tags": ["chapter"], "source": chapter["id"],
                    "part": chapter["part"], "ordinal": chapter["ordinal"],
                    "data": {"dir": f"{directory}/lab", "track": "chapter", "platforms": [],
                             "prerequisites": [chapter["id"]], "objectives": [], "commands": commands,
                             "solution_dir": "../solutions/lab", "verify": {}, "requires": [],
                             "validation": {}, "readme": "../lab.md", "safety": []}}

    # References, links and dangling checks.
    known = set(items) | set(planned)
    stems: dict[str, str] = {}
    for record in items.values():
        if record["kind"] == "note":
            stem = record["data"].get("stem", "")
            if stem.lower() in stems:
                problems.append((record["path"], "warning",
                                 f"note file name {stem!r} is not unique in the vault; wikilinks to it are ambiguous"))
            else:
                stems[stem.lower()] = record["id"]
    links: set[tuple[str, str, str]] = set()

    def reference(record: dict[str, Any], targets: Iterable[str], kind: str, what: str) -> None:
        for target in targets:
            if target in known:
                links.add((record["id"], target, kind))
            else:
                problems.append((record["path"], "warning", f"{what} refers to unknown id {target!r}"))

    for record in items.values():
        data = record["data"]
        if record["kind"] == "chapter":
            reference(record, data.get("prerequisites") or [], "prerequisite", "prerequisites")
            reference(record, data.get("next") or [], "next", "next")
        elif record["kind"] in ("quiz", "deck", "bank") and record["source"]:
            reference(record, [record["source"]], "source", "source")
        elif record["kind"] == "challenge":
            reference(record, data.get("skills") or [], "skill", "skills")
        elif record["kind"] == "lab":
            reference(record, data.get("prerequisites") or [], "prerequisite", "prerequisites")
        elif record["kind"] == "note":
            for target in data.get("wikilinks") or []:
                resolved = stems.get(target.lower())
                if resolved:
                    links.add((record["id"], resolved, "wikilink"))
                else:
                    problems.append((record["path"], "warning", f"wikilink [[{target}]] has no matching note"))
            for target in data.get("sources") or []:
                if target in known:
                    links.add((record["id"], target, "source"))
    for row in conn.execute("SELECT id, COUNT(*) AS n, MIN(path) AS first, MAX(path) AS last "
                            "FROM idx_iq GROUP BY id HAVING n > 1").fetchall():
        problems.append((row["last"], "error",
                         f"duplicate interview question id {row['id']!r} (also in {row['first']})"))

    conn.execute("DELETE FROM idx_items")
    conn.executemany(
        "INSERT INTO idx_items (id, kind, title, path, domain, difficulty, part, ordinal, source, tags, data) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        [(r["id"], r["kind"], r["title"], r["path"], r["domain"], r["difficulty"], r["part"],
          r["ordinal"], r["source"], json.dumps(r["tags"]), json.dumps(r["data"])) for r in items.values()])
    conn.execute("DELETE FROM idx_links")
    conn.executemany("INSERT INTO idx_links (src, dst, kind) VALUES (?, ?, ?)", sorted(links))
    conn.execute("DELETE FROM idx_problems")
    conn.executemany("INSERT INTO idx_problems (path, severity, message) VALUES (?, ?, ?)", sorted(set(problems)))


# --------------------------------------------------------------------------- public: indexing
def build_index(app: App, full: bool = False) -> IndexReport:
    """Bring the index up to date with the repository and report counts and problems.

    Incremental by default; ``full=True`` discards the cache first. Safe to call often: when
    nothing changed the cost is one directory walk.
    """
    root = app.require_root()
    started = time.monotonic()
    with db.transaction(app.conn) as conn:
        rebuilt = _ensure_schema(conn, root, full)
        current = _scan(root)
        cached = {row["path"]: (row["mtime_ns"], row["size"])
                  for row in conn.execute("SELECT path, mtime_ns, size FROM idx_files")}
        removed = [path for path in cached if path not in current]
        changed = [path for path, stat in current.items() if cached.get(path) != stat[:2]]
        for path in removed:
            _remove_file(conn, path)
        for path in sorted(changed):
            _store_file(conn, root, path, current[path])
        if rebuilt or removed or changed:
            _finalize(conn, root)
        conn.execute("INSERT OR REPLACE INTO idx_meta (key, value) VALUES ('indexed_at', ?)", (app.now_iso(),))
    return IndexReport(counts=counts(app), problems=problems(app), files_seen=len(current),
                       files_parsed=len(changed), files_removed=len(removed),
                       seconds=time.monotonic() - started, search_mode=search_mode(app.conn),
                       rebuilt=rebuilt)


def ensure_index(app: App) -> None:
    """Refresh the index once per :class:`App` (call at the top of anything that reads content)."""
    if getattr(app, "_index_fresh", False):
        return
    build_index(app)
    object.__setattr__(app, "_index_fresh", True)


def invalidate(app: App) -> None:
    """Make the next :func:`ensure_index` look at the disk again (long-running processes)."""
    object.__setattr__(app, "_index_fresh", False)


def is_indexed(app: App) -> bool:
    return db.table_exists(app.conn, "idx_items")


# --------------------------------------------------------------------------- public: queries
def _item(row: sqlite3.Row | dict[str, Any]) -> Item:
    cls = _CLASSES.get(row["kind"], Item)
    return cls(id=row["id"], kind=row["kind"], title=row["title"], path=row["path"],
               domain=row["domain"], difficulty=row["difficulty"],
               tags=tuple(json.loads(row["tags"])), source=row["source"], part=row["part"],
               ordinal=row["ordinal"], data=json.loads(row["data"]))


def get_item(app: App, item_id: str) -> Item | None:
    """The item with exactly this id, or ``None``."""
    if not is_indexed(app):
        return None
    row = app.conn.execute("SELECT * FROM idx_items WHERE id = ?", (item_id,)).fetchone()
    return _item(row) if row else None


def list_items(app: App, kind: str | None = None, domain: str | None = None,
               part: int | None = None, source: str | None = None) -> list[Item]:
    """Items filtered by any combination of kind, domain, part and source, in reading order."""
    if not is_indexed(app):
        return []
    where, params = ["1 = 1"], []
    for column, value in (("kind", kind), ("domain", domain), ("part", part), ("source", source)):
        if value is not None:
            where.append(f"{column} = ?")
            params.append(value)
    rows = app.conn.execute(
        f"SELECT * FROM idx_items WHERE {' AND '.join(where)} "
        "ORDER BY kind, part IS NULL, part, ordinal IS NULL, ordinal, path, id", params).fetchall()
    return [_item(row) for row in rows]


def is_chapter_number(text: str) -> bool:
    """True for the chapter shorthand ``4.04`` / ``4-4``."""
    return _CHAPTER_SHORTHAND_RE.match(text.strip()) is not None


def resolve(app: App, text: str, kind: str | None = None) -> Item:
    """Find the item a user means.

    Accepts an exact id, a chapter shorthand (``4.04`` or ``4-4``), or any fragment that
    matches exactly one id of the requested kind. Raises :class:`NotFoundError` listing the
    candidates otherwise - guessing between two chapters would record progress on the wrong one.
    """
    ensure_index(app)
    wanted = text.strip()
    exact = get_item(app, wanted)
    if exact is not None and (kind is None or exact.kind == kind):
        return exact
    candidates = list_items(app, kind=kind)
    shorthand = _CHAPTER_SHORTHAND_RE.match(wanted)
    if shorthand and kind in (None, "chapter"):
        part, ordinal = int(shorthand.group(1)), int(shorthand.group(2))
        for item in candidates:
            if item.kind == "chapter" and item.part == part and item.ordinal == ordinal:
                return item
    lowered = wanted.lower()
    matches = [item for item in candidates if lowered and lowered in item.id.lower()]
    if len(matches) == 1:
        return matches[0]
    what = kind or "item"
    if matches:
        shown = ", ".join(m.id for m in matches[:8]) + (" …" if len(matches) > 8 else "")
        raise NotFoundError(f"'{wanted}' matches several {what} ids: {shown}. Use the full id.")
    close = difflib.get_close_matches(wanted, [c.id for c in candidates], n=3, cutoff=0.5)
    hint = f" Did you mean: {', '.join(close)}?" if close else ""
    raise NotFoundError(f"No {what} with id '{wanted}'.{hint} List what exists with 'eng index' "
                        "or the matching 'list' command.")


def links_from(app: App, item_id: str, kind: str | None = None) -> list[tuple[str, str]]:
    """Outgoing references of an item as ``(target id, link kind)``."""
    if not is_indexed(app):
        return []
    sql = "SELECT dst, kind FROM idx_links WHERE src = ?" + (" AND kind = ?" if kind else "") + " ORDER BY kind, dst"
    return [(r["dst"], r["kind"]) for r in app.conn.execute(sql, (item_id, kind) if kind else (item_id,))]


def backlinks(app: App, item_id: str, kind: str | None = None) -> list[tuple[str, str]]:
    """Incoming references as ``(source id, link kind)`` - e.g. notes that wikilink to a note,
    challenges whose ``skills`` name a chapter."""
    if not is_indexed(app):
        return []
    sql = "SELECT src, kind FROM idx_links WHERE dst = ?" + (" AND kind = ?" if kind else "") + " ORDER BY kind, src"
    return [(r["src"], r["kind"]) for r in app.conn.execute(sql, (item_id, kind) if kind else (item_id,))]


def problems(app: App) -> list[Problem]:
    """Content problems found by the last index run, errors first."""
    if not db.table_exists(app.conn, "idx_problems"):
        return []
    rows = app.conn.execute("SELECT path, severity, message FROM idx_problems "
                            "ORDER BY severity, path, message").fetchall()
    return [Problem(r["path"], r["severity"], r["message"]) for r in rows]


def counts(app: App) -> dict[str, int]:
    """Number of indexed items per kind, plus flashcards and interview questions."""
    if not is_indexed(app):
        return {}
    result = {kind: 0 for kind in KINDS}
    for row in app.conn.execute("SELECT kind, COUNT(*) AS n FROM idx_items GROUP BY kind"):
        result[row["kind"]] = row["n"]
    result["planned_chapters"] = sum(len(p.planned) for p in list_items(app, kind="part"))
    result["flashcards"] = db.scalar(app.conn, _CARDS_FROM.format(cols="COUNT(*)"), default=0)
    result["quiz_questions"] = db.scalar(app.conn, "SELECT COUNT(*) FROM idx_search WHERE kind = 'question'", default=0)
    result["interview_questions"] = db.scalar(app.conn, "SELECT COUNT(*) FROM idx_iq", default=0)
    return result


# Cards of a deck id claimed by two files belong to the file that won the id (see _finalize).
_CARDS_FROM = "SELECT {cols} FROM idx_cards c JOIN idx_items i ON i.id = c.deck_id AND i.path = c.path"


def deck_cards(app: App, deck_id: str) -> list[dict[str, Any]]:
    """Cards of a deck in file order: ``deck_id, card_id, front, back, tags``."""
    if not is_indexed(app):
        return []
    rows = app.conn.execute(_CARDS_FROM.format(cols="c.deck_id, c.card_id, c.front, c.back, c.tags")
                            + " WHERE c.deck_id = ? ORDER BY c.position", (deck_id,)).fetchall()
    return [{**dict(r), "tags": json.loads(r["tags"])} for r in rows]


def get_card(app: App, deck_id: str, card_id: str) -> dict[str, Any] | None:
    """One card, or ``None`` if it no longer exists in the content."""
    if not is_indexed(app):
        return None
    row = app.conn.execute(_CARDS_FROM.format(cols="c.deck_id, c.card_id, c.front, c.back, c.tags")
                           + " WHERE c.deck_id = ? AND c.card_id = ?", (deck_id, card_id)).fetchone()
    return {**dict(row), "tags": json.loads(row["tags"])} if row else None


def interview_questions(app: App, category: str | None = None, level: str | None = None,
                        min_difficulty: int | None = None, max_difficulty: int | None = None,
                        bank_id: str | None = None) -> list[dict[str, Any]]:
    """Indexed interview questions (question text and metadata only - no model answers)."""
    if not is_indexed(app):
        return []
    where, params = ["1 = 1"], []
    for clause, value in (("category = ?", category), ("level = ?", level), ("bank_id = ?", bank_id),
                          ("difficulty >= ?", min_difficulty), ("difficulty <= ?", max_difficulty)):
        if value is not None:
            where.append(clause)
            params.append(value)
    rows = app.conn.execute(
        "SELECT id, bank_id, category, level, difficulty, tags, question, n_key_points, path FROM idx_iq "
        f"WHERE {' AND '.join(where)} GROUP BY id ORDER BY bank_id, position", params).fetchall()
    return [{**dict(r), "tags": json.loads(r["tags"])} for r in rows]


def read_markdown(app: App, item: Item) -> str:
    """The Markdown body of an item's file without its front matter (for display)."""
    from .textutil import read_text, split_front_matter

    text, problem = read_text(app.abspath(item.path))
    if text is None:
        raise NotFoundError(f"Cannot read {item.path}: {problem}")
    return split_front_matter(text)[1]
