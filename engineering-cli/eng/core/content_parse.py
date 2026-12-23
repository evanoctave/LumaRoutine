"""Per-file parsers: turn one content file into index records (CONVENTIONS sections 2-13).

Each parser sees exactly one file and never raises for bad content - it appends to
``Parsed.problems`` and returns whatever is still usable. That isolation is what makes the
index incremental: the result for a file depends only on that file, so it can be cached by
mtime/size. Everything that needs two files (duplicate ids, dangling references, a chapter's
sibling quiz, backlinks) happens later in :func:`eng.core.content.build_index`.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath
from typing import Any

from . import textutil
from .grading import question_problem

#: Directories never descended into. Mirrors scripts/validate_content.py plus build output.
SKIP_DIRS = frozenset({
    ".git", "third_party", "node_modules", ".venv", "venv", "build", "__pycache__",
    ".pytest_cache", "dist", ".engos", "skeleton", ".obsidian", "CMakeFiles", "obj_dir",
})
#: Directories holding answers. They are not indexed at all, so search can never spoil an
#: exercise, a challenge or an assessment (CONVENTIONS ground rule 3).
SPOILER_DIRS = frozenset({"solution", "solutions"})
#: Hint files are revealed one hint at a time by the challenge machinery, never by search.
SPOILER_FILES = frozenset({"hints.md"})

MANIFEST_KINDS = frozenset({"challenge", "lab", "assessment", "template"})
_ID_RE = re.compile(r"^[a-z0-9][a-z0-9._-]*$")
_LEADING_NUMBER_RE = re.compile(r"^(\d+)[-_]")
_TOC_PART_RE = re.compile(r"^##\s+Part\s+(\d+)\s*[—–-]+\s*(.*?)\s*(?:\(`([^`]+)`\))?\s*$")
_TOC_ROW_RE = re.compile(r"^\|\s*(\d+)\s*\|\s*`([^`]+)`\s*\|\s*(.*?)\s*\|\s*$")


@dataclass
class Parsed:
    """What one file contributes to the index."""

    records: list[dict[str, Any]] = field(default_factory=list)
    cards: list[dict[str, Any]] = field(default_factory=list)
    iq: list[dict[str, Any]] = field(default_factory=list)
    search: list[dict[str, Any]] = field(default_factory=list)
    problems: list[dict[str, str]] = field(default_factory=list)

    def error(self, message: str) -> None:
        self.problems.append({"severity": "error", "message": message})

    def warn(self, message: str) -> None:
        self.problems.append({"severity": "warning", "message": message})


def skip_dir(name: str) -> bool:
    """True for directories the indexer must not enter."""
    return (name in SKIP_DIRS or name in SPOILER_DIRS or name.startswith("build-")
            or name.endswith(".egg-info"))


def classify(parts: tuple[str, ...]) -> str | None:
    """Map a repository-relative path (as parts) to the parser kind, or ``None`` to ignore."""
    name = parts[-1]
    top = parts[0]
    if name == "quiz.yaml" or name.endswith(".quiz.yaml"):
        return "quiz"
    if name == "flashcards.yaml" or name.endswith(".flashcards.yaml"):
        return "deck"
    if name == "interview.yaml" or (top == "interview-preparation" and "question-bank" in parts
                                    and name.endswith((".yaml", ".yml"))):
        return "bank"
    if name in ("challenge.yaml", "lab.yaml", "assessment.yaml", "template.yaml"):
        return name[:-5]
    if not name.endswith(".md") or name in SPOILER_FILES:
        return None
    if top == "textbooks":
        if len(parts) == 2 and name == "TABLE_OF_CONTENTS.md":
            return "toc"
        if len(parts) == 4 and name == "README.md":
            return "chapter"
    if top == "knowledge-base" and "scripts" not in parts and name != "README.md":
        return "note"
    if top == "reusable-libraries" and len(parts) == 4 and name == "README.md":
        return "library"
    return "doc"


def leading_number(name: str) -> int | None:
    """``04-gpio`` -> 4; ``None`` when the name does not start with digits and a dash."""
    match = _LEADING_NUMBER_RE.match(name)
    return int(match.group(1)) if match else None


def _record(item_id: str, kind: str, title: str, *, domain: Any = None, difficulty: Any = None,
            tags: Any = None, source: Any = None, part: int | None = None,
            ordinal: int | None = None, data: dict[str, Any] | None = None) -> dict[str, Any]:
    return {
        "id": item_id, "kind": kind, "title": " ".join(str(title).split()) or item_id,
        "domain": str(domain) if isinstance(domain, str) and domain else None,
        "difficulty": textutil.as_int(difficulty),
        "tags": textutil.as_str_list(tags),
        "source": str(source) if isinstance(source, str) and source else None,
        "part": part, "ordinal": ordinal,
        "data": textutil.jsonable(data or {}),
    }


def _valid_id(value: Any, out: Parsed, what: str) -> str | None:
    """Return a usable id or ``None`` (after recording why)."""
    if not isinstance(value, str) or not value.strip():
        out.error(f"{what} has no id")
        return None
    value = value.strip()
    if not _ID_RE.match(value):
        out.warn(f"{what} id {value!r} is not kebab-case [a-z0-9._-]")
    return value


def _search_row(doc_id: str, item_id: str, kind: str, title: str, heads: str, body: str) -> dict[str, Any]:
    return {"doc_id": doc_id, "item_id": item_id, "kind": kind, "title": title,
            "headings": heads, "body": body}


# --------------------------------------------------------------------------- markdown
def _parse_markdown(root: Path, rel: str, kind: str, out: Parsed) -> None:
    text, problem = textutil.read_text(root / rel)
    if text is None:
        out.error(problem or "cannot read")
        return
    meta, body, problem = textutil.split_front_matter(text)
    if problem:
        out.error(problem)
    path = PurePosixPath(rel)
    parts = path.parts
    heads = textutil.headings(body)
    title = meta.get("title") if isinstance(meta.get("title"), str) else None
    title = title or next((t for level, t in heads if level == 1), None)
    data: dict[str, Any] = {"dir": str(path.parent), "type": meta.get("type"),
                            "status": meta.get("status"), "updated": meta.get("updated")}
    part = ordinal = None
    source = None
    raw_id = meta.get("id") if isinstance(meta.get("id"), str) and meta["id"].strip() else None

    if kind == "chapter":
        part, ordinal = leading_number(parts[1]), leading_number(parts[2])
        if raw_id is None:
            out.error("chapter README has no front matter id (CONVENTIONS section 2)")
            raw_id = f"tb-{part}-{parts[2]}" if part is not None else f"path:{rel}"
        title = title or parts[2]
        data.update({
            "prerequisites": textutil.as_str_list(meta.get("prerequisites")),
            "next": textutil.as_str_list(meta.get("next")),
            "verified": meta.get("verified"), "part_dir": parts[1], "chapter_dir": parts[2],
            "sections": [t for level, t in heads if level == 2],
            "words": textutil.word_count(body),
        })
        for key in ("prerequisites", "next", "tags"):
            if meta.get(key) is not None and not isinstance(meta.get(key), list):
                out.error(f"front matter '{key}' must be a list")
    elif kind == "note":
        if raw_id is None:
            out.warn("note has no front matter id; using kb-<file name>")
            raw_id = f"kb-{path.stem}"
        title = title or path.stem
        data.update({"stem": path.stem, "aliases": textutil.as_str_list(meta.get("aliases")),
                     "sources": textutil.as_str_list(meta.get("sources")),
                     "wikilinks": textutil.wikilinks(body)})
    elif kind == "library":
        raw_id = raw_id or f"lib-{parts[1]}-{parts[2]}"
        title = title or parts[2]
        data.update({"language": parts[1], "name": parts[2]})
    else:  # generic doc
        raw_id = raw_id or f"path:{rel}"
        title = title or (path.parent.name if path.name == "README.md" and len(parts) > 1 else path.stem)
        data["role"] = path.stem.lower()

    item_id = raw_id.strip()
    if not item_id.startswith("path:") and not _ID_RE.match(item_id):
        out.warn(f"id {item_id!r} is not kebab-case [a-z0-9._-]")
    out.records.append(_record(item_id, kind, title, domain=meta.get("domain"),
                               difficulty=meta.get("difficulty"), tags=meta.get("tags"),
                               source=source, part=part, ordinal=ordinal, data=data))
    out.search.append(_search_row(item_id, item_id, kind, title,
                                  "\n".join(t for _level, t in heads), body))


def _parse_toc(root: Path, rel: str, out: Parsed) -> None:
    """The table of contents defines the parts and every *planned* chapter id."""
    _parse_markdown(root, rel, "doc", out)
    text, _problem = textutil.read_text(root / rel)
    if text is None:
        return
    found: list[dict[str, Any]] = []
    for line in text.splitlines():
        match = _TOC_PART_RE.match(line)
        if match:
            found.append({"number": int(match.group(1)), "title": match.group(2).strip(),
                          "dir": match.group(3), "planned": []})
            continue
        row = _TOC_ROW_RE.match(line)
        if row and found:
            found[-1]["planned"].append({"number": int(row.group(1)), "id": row.group(2).strip(),
                                         "title": row.group(3).strip()})
    for entry in found:
        out.records.append(_record(f"tb-part-{entry['number']}", "part", entry["title"],
                                   part=entry["number"], ordinal=entry["number"], data=entry))
    if not found:
        out.warn("no '## Part N — Title (`dir`)' headings found; parts will be inferred from directories")


# --------------------------------------------------------------------------- YAML manifests
def _load_mapping(root: Path, rel: str, out: Parsed, what: str) -> dict[str, Any] | None:
    data, problem = textutil.load_yaml_file(root / rel)
    if problem:
        out.error(problem)
        return None
    if not isinstance(data, dict):
        out.error(f"{what} must be a YAML mapping")
        return None
    return data


def _parse_quiz(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "quiz file")
    if doc is None:
        return
    quiz_id = _valid_id(doc.get("quiz_id"), out, "quiz")
    if quiz_id is None:
        return
    title = doc.get("title") or quiz_id
    questions = doc.get("questions")
    if not isinstance(questions, list):
        out.error("quiz has no 'questions' list")
        questions = []
    seen: set[str] = set()
    valid_ids: list[str] = []
    for number, question in enumerate(questions, start=1):
        problem = question_problem(question)
        if problem is None and question["id"] in seen:
            problem = f"duplicate question id {question['id']!r}"
        if problem:
            out.error(f"question #{number}: {problem} (question skipped)")
            continue
        seen.add(question["id"])
        valid_ids.append(question["id"])
        choices = "\n".join(str(c) for c in question.get("choices") or [])
        out.search.append(_search_row(f"{quiz_id}#{question['id']}", quiz_id, "question",
                                      str(title), " ".join(textutil.as_str_list(question.get("tags"))),
                                      f"{question['prompt']}\n{choices}"))
    out.records.append(_record(quiz_id, "quiz", title, source=doc.get("source"), data={
        "dir": str(PurePosixPath(rel).parent), "file": PurePosixPath(rel).name,
        "n_questions": len(valid_ids), "question_ids": valid_ids}))


def _parse_deck(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "flashcards file")
    if doc is None:
        return
    deck_id = _valid_id(doc.get("deck_id"), out, "deck")
    if deck_id is None:
        return
    title = doc.get("title") or deck_id
    cards = doc.get("cards")
    if not isinstance(cards, list):
        out.error("deck has no 'cards' list")
        cards = []
    seen: set[str] = set()
    for number, card in enumerate(cards, start=1):
        if not isinstance(card, dict) or not isinstance(card.get("id"), str) \
                or not isinstance(card.get("front"), str) or not isinstance(card.get("back"), str):
            out.error(f"card #{number}: needs string 'id', 'front' and 'back' (card skipped)")
            continue
        if card["id"] in seen:
            out.error(f"card #{number}: duplicate card id {card['id']!r} (card skipped)")
            continue
        seen.add(card["id"])
        tags = textutil.as_str_list(card.get("tags"))
        out.cards.append({"deck_id": deck_id, "card_id": card["id"], "position": len(out.cards),
                          "front": card["front"].strip(), "back": card["back"].strip(), "tags": tags})
        out.search.append(_search_row(f"{deck_id}#{card['id']}", deck_id, "card", str(title),
                                      " ".join(tags), f"{card['front']}\n{card['back']}"))
    out.records.append(_record(deck_id, "deck", title, source=doc.get("source"), data={
        "dir": str(PurePosixPath(rel).parent), "file": PurePosixPath(rel).name,
        "n_cards": len(out.cards)}))


def _parse_bank(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "interview bank")
    if doc is None:
        return
    bank_id = _valid_id(doc.get("bank_id"), out, "interview bank")
    if bank_id is None:
        return
    title = doc.get("title") or bank_id
    category = doc.get("category") if isinstance(doc.get("category"), str) else None
    if category is None:
        out.error("interview bank has no 'category'")
    questions = doc.get("questions")
    if not isinstance(questions, list):
        out.error("interview bank has no 'questions' list")
        questions = []
    seen: set[str] = set()
    for number, question in enumerate(questions, start=1):
        if not isinstance(question, dict) or not isinstance(question.get("id"), str) \
                or not isinstance(question.get("question"), str):
            out.error(f"question #{number}: needs string 'id' and 'question' (question skipped)")
            continue
        if question["id"] in seen:
            out.error(f"question #{number}: duplicate id {question['id']!r} (question skipped)")
            continue
        seen.add(question["id"])
        key_points = question.get("key_points")
        if not isinstance(key_points, list) or not key_points:
            out.warn(f"question {question['id']}: no key_points, so it cannot be self-graded")
            key_points = []
        tags = textutil.as_str_list(question.get("tags"))
        q_category = question.get("category") if isinstance(question.get("category"), str) else category
        out.iq.append({"id": question["id"], "bank_id": bank_id, "category": q_category,
                       "level": question.get("level") if isinstance(question.get("level"), str) else None,
                       "difficulty": textutil.as_int(question.get("difficulty")),
                       "tags": tags, "question": question["question"].strip(),
                       "n_key_points": len(key_points), "position": len(out.iq)})
        # Only the question is searchable: model answers stay behind the practice flow.
        out.search.append(_search_row(f"{bank_id}#{question['id']}", bank_id, "interview", str(title),
                                      " ".join(tags), question["question"]))
    out.records.append(_record(bank_id, "bank", title, source=doc.get("source"), data={
        "dir": str(PurePosixPath(rel).parent), "file": PurePosixPath(rel).name,
        "category": category, "n_questions": len(out.iq),
        "chapter_level": PurePosixPath(rel).name == "interview.yaml"}))


def _commands(doc: dict[str, Any], out: Parsed) -> dict[str, str]:
    commands = doc.get("commands")
    if commands is None:
        return {}
    if not isinstance(commands, dict):
        out.error("'commands' must be a mapping")
        return {}
    return {str(k): v for k, v in commands.items() if isinstance(v, str) and v.strip()}


def _verify(doc: dict[str, Any]) -> dict[str, Any]:
    return doc["verify"] if isinstance(doc.get("verify"), dict) else {}


def _parse_challenge(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "challenge manifest")
    if doc is None:
        return
    item_id = _valid_id(doc.get("id"), out, "challenge")
    if item_id is None:
        return
    path = PurePosixPath(rel)
    commands = _commands(doc, out)
    kind = doc.get("kind") if isinstance(doc.get("kind"), str) else None
    if kind != "design" and "test" not in commands:
        out.error("commands.test is missing, so the challenge cannot be checked")
    files = doc.get("files") if isinstance(doc.get("files"), dict) else {}
    summary = doc.get("summary") if isinstance(doc.get("summary"), str) else ""
    data = {
        "dir": str(path.parent), "origin": path.parts[0], "challenge_kind": kind,
        "category": doc.get("category"), "language": doc.get("language"),
        "estimated_minutes": textutil.as_int(doc.get("estimated_minutes")),
        "tools": textutil.as_str_list(doc.get("tools")), "summary": summary.strip(),
        "commands": commands,
        "editable": textutil.as_str_list(files.get("editable")),
        "readonly": textutil.as_str_list(files.get("readonly")),
        "hints": str(doc.get("hints") or "hints.md"),
        "solution_dir": str(doc.get("solution_dir") or "solution"),
        "verify": _verify(doc), "requires": textutil.as_str_list(doc.get("requires")),
        "platforms": textutil.as_str_list(doc.get("platforms")),
        "skills": textutil.as_str_list(doc.get("skills")),
    }
    title = doc.get("title") or item_id
    out.records.append(_record(item_id, "challenge", title, difficulty=doc.get("difficulty"),
                               tags=[t for t in (kind, doc.get("category"), doc.get("language")) if isinstance(t, str)],
                               data=data))
    out.search.append(_search_row(item_id, item_id, "challenge", str(title),
                                  " ".join(str(v) for v in (kind, doc.get("category"), doc.get("language")) if v),
                                  summary))


def _parse_lab(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "lab manifest")
    if doc is None:
        return
    item_id = _valid_id(doc.get("id"), out, "lab")
    if item_id is None:
        return
    path = PurePosixPath(rel)
    track = doc.get("track") if doc.get("track") in ("hardware", "firmware") else None
    if track is None:
        out.error("track must be 'hardware' or 'firmware'")
    objectives = textutil.as_str_list(doc.get("objectives"))
    data = {
        "dir": str(path.parent), "track": track or path.parts[0].split("-")[0],
        "platforms": textutil.as_str_list(doc.get("platforms")),
        "estimated_hours": doc.get("estimated_hours"),
        "prerequisites": textutil.as_str_list(doc.get("prerequisites")),
        "objectives": objectives, "bom": doc.get("bom") if isinstance(doc.get("bom"), list) else [],
        "simulation": doc.get("simulation") if isinstance(doc.get("simulation"), dict) else {},
        "validation": doc.get("validation") if isinstance(doc.get("validation"), dict) else {},
        "commands": _commands(doc, out), "solution_dir": str(doc.get("solution_dir") or "solution"),
        "verify": _verify(doc), "requires": textutil.as_str_list(doc.get("requires")),
        "safety": textutil.as_str_list(doc.get("safety")), "readme": "README.md",
    }
    title = doc.get("title") or item_id
    out.records.append(_record(item_id, "lab", title, difficulty=doc.get("difficulty"),
                               tags=[data["track"], *data["platforms"]], data=data))
    out.search.append(_search_row(item_id, item_id, "lab", str(title), data["track"],
                                  "\n".join(objectives)))


def _parse_assessment(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "assessment manifest")
    if doc is None:
        return
    item_id = _valid_id(doc.get("id"), out, "assessment")
    if item_id is None:
        return
    parts: list[dict[str, Any]] = []
    for number, part in enumerate(doc.get("parts") if isinstance(doc.get("parts"), list) else [], start=1):
        if not isinstance(part, dict) or part.get("kind") not in ("quiz", "practical", "written", "oral"):
            out.error(f"part #{number}: kind must be quiz, practical, written or oral (part skipped)")
            continue
        weight = part.get("weight")
        if isinstance(weight, bool) or not isinstance(weight, (int, float)) or weight < 0:
            out.error(f"part #{number}: 'weight' must be a non-negative number (part skipped)")
            continue
        parts.append({"kind": part["kind"], "weight": float(weight), "file": part.get("file"),
                      "dir": part.get("dir"), "rubric": part.get("rubric")})
    if not parts:
        out.error("assessment has no usable parts")
    time_limit = textutil.as_int(doc.get("time_limit_minutes"))
    if time_limit is None or time_limit <= 0:
        out.error("time_limit_minutes must be a positive integer")
    passing = doc.get("passing_score")
    if isinstance(passing, bool) or not isinstance(passing, (int, float)):
        out.warn("passing_score missing or not a number; 70 is assumed")
        passing = 70
    domains = textutil.as_str_list(doc.get("domains"))
    title = doc.get("title") or item_id
    out.records.append(_record(item_id, "assessment", title, domain=domains[0] if domains else None,
                               tags=[str(doc.get("level"))] if doc.get("level") else [], data={
        "dir": str(PurePosixPath(rel).parent), "level": doc.get("level"), "domains": domains,
        "time_limit_minutes": time_limit, "parts": parts, "passing_score": float(passing),
        "mastery_evidence": doc.get("mastery_evidence")}))
    out.search.append(_search_row(item_id, item_id, "assessment", str(title),
                                  " ".join([str(doc.get("level") or ""), *domains]), ""))


def _parse_template(root: Path, rel: str, out: Parsed) -> None:
    doc = _load_mapping(root, rel, out, "template manifest")
    if doc is None:
        return
    name = doc.get("name")
    if not isinstance(name, str) or not name.strip():
        out.error("template has no 'name'")
        return
    item_id = f"template-{name.strip()}"
    title = doc.get("title") or name
    description = doc.get("description") if isinstance(doc.get("description"), str) else ""
    out.records.append(_record(item_id, "template", title, data={
        "dir": str(PurePosixPath(rel).parent), "name": name.strip(), "description": description,
        "variables": doc.get("variables") if isinstance(doc.get("variables"), list) else [],
        "post_create": textutil.as_str_list(doc.get("post_create")),
        "verify": _verify(doc), "requires": textutil.as_str_list(doc.get("requires"))}))
    out.search.append(_search_row(item_id, item_id, "template", str(title), name, description))


_PARSERS = {
    "quiz": _parse_quiz, "deck": _parse_deck, "bank": _parse_bank, "challenge": _parse_challenge,
    "lab": _parse_lab, "assessment": _parse_assessment, "template": _parse_template,
    "toc": _parse_toc,
}


def parse_file(root: Path, rel: str, kind: str) -> Parsed:
    """Parse one file. Any unexpected exception becomes a reported problem, not a crash."""
    out = Parsed()
    try:
        if kind in _PARSERS:
            _PARSERS[kind](root, rel, out)
        else:
            _parse_markdown(root, rel, kind, out)
    except Exception as exc:  # noqa: BLE001 - the indexer must survive any single bad file
        out.records.clear()
        out.cards.clear()
        out.iq.clear()
        out.search.clear()
        out.error(f"could not be indexed ({type(exc).__name__}: {exc})")
    return out
