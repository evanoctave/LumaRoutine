"""Small, dependency-light helpers for reading Markdown and YAML content files.

All functions here are tolerant: content is written by many hands while this code runs, so a
malformed file must become a reported problem, never an exception that stops the indexer.
"""
from __future__ import annotations

import re
from pathlib import Path
from typing import Any

import yaml

try:  # the C loader is ~10x faster; fall back silently where libyaml is not compiled in
    from yaml import CSafeLoader as _Loader
except ImportError:  # pragma: no cover - depends on how PyYAML was built
    from yaml import SafeLoader as _Loader  # type: ignore[assignment]

_FRONT_MATTER_RE = re.compile(r"^---[ \t]*\r?\n(.*?)\r?\n---[ \t]*(\r?\n|$)", re.S)
_HEADING_RE = re.compile(r"^(#{1,6})[ \t]+(.+?)[ \t]*#*[ \t]*$")
_FENCE_RE = re.compile(r"^[ \t]{0,3}(```|~~~)")
_WIKILINK_RE = re.compile(r"\[\[([^\]\|#\n]+)(?:#[^\]\|\n]*)?(?:\|[^\]\n]*)?\]\]")
_INLINE_CODE_RE = re.compile(r"`[^`\n]*`")

#: Files larger than this are not parsed (a core dump renamed .md must not stall the index).
MAX_TEXT_BYTES = 4 * 1024 * 1024


def read_text(path: Path) -> tuple[str | None, str | None]:
    """Return ``(text, problem)``; exactly one of them is ``None``."""
    try:
        if path.stat().st_size > MAX_TEXT_BYTES:
            return None, f"file is larger than {MAX_TEXT_BYTES // (1024 * 1024)} MiB; not indexed"
        return path.read_text(encoding="utf-8"), None
    except UnicodeDecodeError as exc:
        return None, f"not valid UTF-8: {exc}"
    except OSError as exc:
        return None, f"cannot read: {exc}"


def load_yaml_text(text: str) -> tuple[Any, str | None]:
    """Parse YAML safely. Returns ``(data, problem)``."""
    try:
        return yaml.load(text, Loader=_Loader), None  # noqa: S506 - _Loader is a SafeLoader
    except yaml.YAMLError as exc:
        return None, "YAML parse error: " + " ".join(str(exc).split())
    except (ValueError, RecursionError) as exc:  # e.g. invalid dates, absurd nesting
        return None, f"YAML parse error: {exc}"


def load_yaml_file(path: Path) -> tuple[Any, str | None]:
    """Read and parse a YAML file. Returns ``(data, problem)``."""
    text, problem = read_text(path)
    if text is None:
        return None, problem
    return load_yaml_text(text)


def split_front_matter(text: str) -> tuple[dict[str, Any], str, str | None]:
    """Split a Markdown document into ``(front matter, body, problem)``.

    A missing block is not a problem here (plain READMEs have none); a block that is present
    but unparseable is, and the body is still returned so the file stays searchable.
    """
    if not text.startswith("---"):
        return {}, text, None
    match = _FRONT_MATTER_RE.match(text)
    if not match:
        return {}, text, None
    body = text[match.end():]
    data, problem = load_yaml_text(match.group(1))
    if problem:
        return {}, body, "front matter " + problem
    if data is None:
        return {}, body, None
    if not isinstance(data, dict):
        return {}, body, "front matter must be a YAML mapping"
    return {str(key): value for key, value in data.items()}, body, None


def headings(body: str, max_level: int = 6) -> list[tuple[int, str]]:
    """ATX headings as ``(level, text)``, ignoring ``#`` lines inside fenced code blocks."""
    found: list[tuple[int, str]] = []
    fence: str | None = None
    for line in body.splitlines():
        marker = _FENCE_RE.match(line)
        if marker:
            if fence is None:
                fence = marker.group(1)
            elif marker.group(1) == fence:
                fence = None
            continue
        if fence is not None:
            continue
        match = _HEADING_RE.match(line)
        if match and len(match.group(1)) <= max_level:
            found.append((len(match.group(1)), match.group(2).strip()))
    return found


def first_h1(body: str) -> str | None:
    for level, text in headings(body, max_level=1):
        if level == 1:
            return text
    return None


def strip_code(body: str) -> str:
    """Remove fenced blocks and inline code (so ``[[x]]`` inside code is not a wikilink)."""
    kept: list[str] = []
    fence: str | None = None
    for line in body.splitlines():
        marker = _FENCE_RE.match(line)
        if marker:
            if fence is None:
                fence = marker.group(1)
            elif marker.group(1) == fence:
                fence = None
            continue
        if fence is None:
            kept.append(_INLINE_CODE_RE.sub("", line))
    return "\n".join(kept)


def wikilinks(body: str) -> list[str]:
    """Targets of Obsidian wikilinks (``[[target]]``, ``[[target|label]]``, ``[[target#h]]``)."""
    seen: dict[str, None] = {}
    for match in _WIKILINK_RE.finditer(strip_code(body)):
        target = match.group(1).strip()
        if target:
            seen.setdefault(target, None)
    return list(seen)


def word_count(body: str) -> int:
    """Words outside code, the measure CONVENTIONS section 3 uses for chapter length."""
    return len(re.findall(r"\b[\w'’-]+\b", strip_code(body)))


def as_str_list(value: Any) -> list[str]:
    """Coerce a YAML value to a list of strings (``None`` -> ``[]``, scalar -> one element)."""
    if value is None:
        return []
    if isinstance(value, (list, tuple)):
        return [str(v) for v in value if v is not None]
    return [str(value)]


def as_int(value: Any) -> int | None:
    """An integer if the YAML value is one (booleans are not integers here)."""
    if isinstance(value, bool) or not isinstance(value, int):
        return None
    return value


def jsonable(value: Any) -> Any:
    """Make parsed YAML JSON-serialisable (dates become ISO strings, keys become strings)."""
    if isinstance(value, dict):
        return {str(k): jsonable(v) for k, v in value.items()}
    if isinstance(value, (list, tuple, set)):
        return [jsonable(v) for v in value]
    if value is None or isinstance(value, (str, int, float, bool)):
        return value
    return str(value)
