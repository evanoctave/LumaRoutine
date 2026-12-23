"""Shared parsing for the knowledge-base scripts (validate_links, build_index, find_duplicates).

Standard library plus PyYAML. Python 3.10+.
"""
from __future__ import annotations

import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    print("PyYAML is required (module 'yaml' not found)", file=sys.stderr)
    sys.exit(2)

DEFAULT_VAULT = Path(__file__).resolve().parent.parent
MANIFEST_REL = "_meta/vault-manifest.yaml"
TEMPLATES_REL = "_meta/templates"
MAPS_DIR = "00-maps"
SKIP_PARTS = {".obsidian", ".trash", "__pycache__", ".pytest_cache"}

_FRONT_MATTER = re.compile(r"\A---[ \t]*\n(.*?)\n---[ \t]*(?:\n|\Z)", re.S)
_FENCE = re.compile(r"^\s*(`{3,}|~{3,})(.*)$")
_INLINE_CODE = re.compile(r"(?<!`)(`+)(?!`)(.+?)(?<!`)\1(?!`)")
_HTML_COMMENT = re.compile(r"<!--.*?-->", re.S)
_HEADING = re.compile(r"^ {0,3}(#{1,6})\s+(.*?)(?:\s+#+)?\s*$")
WIKILINK = re.compile(r"!?\[\[([^\[\]\n]+?)\]\]")
MD_LINK = re.compile(
    r"!?\[(?:[^\]\[]|\[[^\]]*\])*\]\(\s*(<[^>\n]*>|[^)\s]+)(?:\s+(?:\"[^\"]*\"|'[^']*'))?\s*\)")
REF_DEF = re.compile(r"^ {0,3}\[[^\]^]+\]:\s+(<[^>]*>|\S+)")


def mask_fences(text: str) -> str:
    """Blank out fenced code blocks, keeping the number of lines unchanged."""
    out: list[str] = []
    fence = ""
    for line in text.split("\n"):
        m = _FENCE.match(line)
        if fence:
            # A fence closes only on the same character, at least as long, with nothing after it.
            if m and m[1][0] == fence[0] and len(m[1]) >= len(fence) and not m[2].strip():
                fence = ""
            out.append("")
        elif m:
            fence = m[1]
            out.append("")
        else:
            out.append(line)
    return "\n".join(out)


def mask_code(text: str) -> str:
    """Blank fenced blocks, inline code and HTML comments; line numbers are preserved."""
    text = _INLINE_CODE.sub(" ", mask_fences(text))
    return _HTML_COMMENT.sub(lambda m: "\n" * m[0].count("\n"), text)


def headings(body: str) -> list[tuple[int, int, str]]:
    """ATX headings outside code fences as (line index, level, text)."""
    found = []
    for i, line in enumerate(mask_fences(body).split("\n")):
        m = _HEADING.match(line)
        if m:
            found.append((i, len(m[1]), m[2].strip()))
    return found


def heading_key(text: str) -> str:
    """Loose form of a heading so that ``[[n#My `code` heading]]`` matches."""
    return " ".join(re.sub(r"[`*_\[\]#|^:]", " ", text).split()).casefold()


@dataclass(frozen=True)
class WikiLink:
    target: str   # file name or path, without ".md"; "" means "this note"
    heading: str
    alias: str
    line: int     # 1-based line in the file


def parse_wikilink(inner: str, line: int = 0) -> WikiLink:
    inner = inner.replace("\\|", "|")  # Obsidian needs an escaped pipe inside tables
    target, _, alias = inner.partition("|")
    target, _, heading = target.partition("#")
    target = target.strip()
    if target.lower().endswith(".md"):
        target = target[:-3]
    return WikiLink(target, heading.strip(), alias.strip(), line)


def as_list(value: object) -> list[str]:
    if value is None:
        return []
    if isinstance(value, (list, tuple)):
        return [str(v) for v in value if v is not None]
    return [str(value)]


@dataclass
class Note:
    path: Path
    rel: str                      # POSIX path relative to the vault
    meta: dict = field(default_factory=dict)
    body: str = ""
    first_line: int = 1           # file line number of the first body line
    problem: str = ""             # front matter problem, if any

    @property
    def stem(self) -> str:
        return self.path.stem

    @property
    def key(self) -> str:
        """Case-insensitive file name, which is how wikilinks resolve."""
        return self.path.stem.lower()

    @property
    def expected_id(self) -> str:
        return f"kb-{self.key}"

    @property
    def id(self) -> str:
        return str(self.meta.get("id") or self.expected_id)

    @property
    def title(self) -> str:
        if self.meta.get("title"):
            return " ".join(str(self.meta["title"]).split())
        return next((t for _, level, t in headings(self.body) if level == 1), self.stem)

    @property
    def type(self) -> str:
        return str(self.meta.get("type") or "")

    @property
    def is_template(self) -> bool:
        return self.rel.startswith(TEMPLATES_REL + "/")

    @property
    def is_map(self) -> bool:
        return self.rel.startswith(MAPS_DIR + "/")

    def wikilinks(self) -> list[WikiLink]:
        found = []
        for offset, line in enumerate(mask_code(self.body).split("\n")):
            for m in WIKILINK.finditer(line):
                found.append(parse_wikilink(m[1], self.first_line + offset))
        return found

    def md_links(self) -> list[tuple[str, int]]:
        """(destination, line) for inline links, images and reference definitions."""
        found = []
        for offset, line in enumerate(mask_code(self.body).split("\n")):
            matches = list(MD_LINK.finditer(line))
            ref = REF_DEF.match(line)
            if ref:
                matches.append(ref)
            for m in matches:
                found.append((m[1].strip("<>"), self.first_line + offset))
        return found


def read_note(vault: Path, path: Path) -> Note:
    note = Note(path=path, rel=path.relative_to(vault).as_posix())
    try:
        text = path.read_text(encoding="utf-8-sig").replace("\r\n", "\n")
    except (OSError, UnicodeDecodeError) as exc:
        note.problem = f"cannot read: {exc}"
        return note
    m = _FRONT_MATTER.match(text)
    if not m:
        note.body, note.problem = text, "missing YAML front matter"
        return note
    note.body = text[m.end():]
    note.first_line = text[: m.end()].count("\n") + 1
    try:
        meta = yaml.safe_load(m[1])
    except (yaml.YAMLError, ValueError) as exc:
        note.problem = "front matter YAML error: " + " ".join(str(exc).split())
        return note
    if isinstance(meta, dict):
        note.meta = meta
    else:
        note.problem = "front matter is not a mapping"
    return note


def load_notes(vault: Path, *, templates: bool = False) -> list[Note]:
    """All note files. README.md, the generated INDEX.md and tooling folders are not notes."""
    notes = []
    for path in sorted(vault.rglob("*.md")):
        parts = path.relative_to(vault).parts
        if not path.is_file() or SKIP_PARTS.intersection(parts):
            continue
        if path.name == "README.md" or parts == ("INDEX.md",) or parts[0] == "scripts":
            continue
        if parts[0] == "_meta" and not (templates and parts[1] == "templates"):
            continue
        notes.append(read_note(vault, path))
    return notes


@dataclass(frozen=True)
class Planned:
    name: str
    dir: str
    moc: str   # map that should list the note ("" for maps themselves)


def load_manifest(vault: Path) -> tuple[dict[str, Planned], str]:
    """Return ({lower-case name: Planned}, problem). A missing manifest is not an error."""
    path = vault / MANIFEST_REL
    if not path.is_file():
        return {}, ""
    try:
        data = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        planned = {}
        for name in [data.get("home"), *as_list(data.get("mocs"))]:
            if name:
                planned[str(name).lower()] = Planned(str(name), MAPS_DIR, "")
        for group in (data.get("groups") or {}).values():
            for name in group.get("notes") or []:
                planned[str(name).lower()] = Planned(str(name), str(group.get("dir", "")),
                                                     str(group.get("moc", "")))
    except (OSError, yaml.YAMLError, AttributeError, TypeError) as exc:
        return {}, "cannot read manifest: " + " ".join(str(exc).split())
    return planned, ""


def by_name(notes: list[Note]) -> dict[str, list[Note]]:
    index: dict[str, list[Note]] = {}
    for note in notes:
        index.setdefault(note.key, []).append(note)
    return index


def resolve(link: WikiLink, names: dict[str, list[Note]]) -> list[Note]:
    """Notes a wikilink can mean. A path form such as ``c/raii`` must match the path suffix."""
    target = link.target.strip("/").lower()
    found = names.get(target.rsplit("/", 1)[-1], [])
    if "/" in target:
        found = [n for n in found if ("/" + n.rel.lower()).endswith(f"/{target}.md")]
    return found


def outside_code(text: str, transform) -> str:
    """Apply ``transform`` to one line while leaving its inline code spans untouched."""
    spans: list[str] = []

    def hide(m: re.Match) -> str:
        spans.append(m[0])
        return f"\x00{len(spans) - 1}\x00"

    text = transform(_INLINE_CODE.sub(hide, text))
    return re.sub("\x00(\\d+)\x00", lambda m: spans[int(m[1])], text)


def plain_text(text: str) -> str:
    """Replace link syntax by its visible label."""
    def wiki(m: re.Match) -> str:
        link = parse_wikilink(m[1])
        return link.alias or link.target or link.heading

    text = WIKILINK.sub(wiki, text)
    return re.sub(r"!?\[((?:[^\]\[]|\[[^\]]*\])*)\]\([^)]*\)", r"\1", text)
