#!/usr/bin/env python3
"""Validate Engineering OS content against docs/CONVENTIONS.md.

Usage:
    python3 scripts/validate_content.py              # whole repository
    python3 scripts/validate_content.py PATH [PATH]  # only these files / directories
    python3 scripts/validate_content.py --strict     # warnings also fail

Checks front matter of Markdown content and the schema of every manifest
(quiz.yaml, flashcards.yaml, interview*.yaml, question-bank/*.yaml, challenge.yaml,
lab.yaml, assessment.yaml, template.yaml), plus global id uniqueness.

Exit status: 0 = clean, 1 = errors found, 2 = usage / environment problem.
Requires PyYAML.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    print("validate_content: PyYAML is required (pip install pyyaml)", file=sys.stderr)
    sys.exit(2)

ROOT = Path(__file__).resolve().parent.parent

SKIP_DIRS = {".git", "third_party", "node_modules", ".venv", "venv", "build", "__pycache__",
             ".pytest_cache", "dist", ".engos", "skeleton"}

FM_TYPES = {"chapter", "note", "moc", "reference", "glossary", "procedure", "lab", "challenge",
            "assessment", "template", "doc", "adr", "guide"}
FM_DOMAINS = {"c", "cpp", "architecture", "toolchain", "embedded", "rtos", "electronics", "digital",
              "fpga", "pcb", "linux", "os", "networking", "systems", "security", "robotics",
              "debugging", "career", "math", "meta"}
QUIZ_TYPES = {"mcq", "multi", "truefalse", "short", "numeric"}
IQ_CATEGORIES = {"c-language", "cpp", "embedded", "rtos", "architecture", "os", "linux", "networking",
                 "electronics", "digital-logic", "debugging", "firmware-design", "system-design",
                 "hardware-design", "behavioral", "dsa"}
IQ_LEVELS = {"intern", "new-grad", "experienced"}
CHALLENGE_KINDS = {"debugging", "programming", "firmware", "design"}
DEBUG_CATEGORIES = {"segfault", "memory-leak", "buffer-overflow", "dangling-pointer", "use-after-free",
                    "race-condition", "deadlock", "stack-overflow", "integer-overflow",
                    "bit-manipulation", "state-machine", "timing", "interrupt", "firmware-crash",
                    "protocol", "network", "corrupted-packet", "sensor", "hardware-config",
                    "build-system", "linker", "performance"}
PROG_CATEGORIES = {"bits", "pointers-memory", "strings-parsing", "data-structures", "fixed-point-dsp",
                   "protocols", "state-machines", "concurrency", "scheduling-timing", "drivers", "cpp",
                   "systems", "algorithms"}
ASSESS_LEVELS = {"diagnostic", "beginner", "intermediate", "advanced", "practical", "debugging",
                 "firmware-design", "electrical", "systems"}
ID_RE = re.compile(r"^[a-z0-9][a-z0-9._-]*$")


class Report:
    def __init__(self) -> None:
        self.errors: list[str] = []
        self.warnings: list[str] = []
        self.ids: dict[str, Path] = {}
        self.counts: dict[str, int] = {}

    def err(self, path: Path, msg: str) -> None:
        self.errors.append(f"{rel(path)}: {msg}")

    def warn(self, path: Path, msg: str) -> None:
        self.warnings.append(f"{rel(path)}: {msg}")

    def count(self, kind: str, n: int = 1) -> None:
        self.counts[kind] = self.counts.get(kind, 0) + n

    def claim_id(self, path: Path, ident: object, what: str) -> None:
        if not isinstance(ident, str) or not ID_RE.match(ident):
            self.err(path, f"{what} id {ident!r} must be kebab-case [a-z0-9._-]")
            return
        prev = self.ids.get(ident)
        # A manifest (challenge.yaml, lab.yaml, ...) and the README.md beside it describe the same
        # item, so they may share one id.
        same_item = (prev is not None and prev.parent == path.parent
                     and "README.md" in (prev.name, path.name))
        if prev is not None and prev != path and not same_item:
            self.err(path, f"duplicate id {ident!r} (also in {rel(prev)})")
        else:
            self.ids[ident] = path


def rel(p: Path) -> str:
    try:
        return str(p.resolve().relative_to(ROOT))
    except ValueError:
        return str(p)


def load_yaml(path: Path, rep: Report):
    try:
        with path.open("r", encoding="utf-8") as fh:
            return yaml.safe_load(fh)
    except yaml.YAMLError as exc:
        rep.err(path, f"YAML parse error: {exc}")
    except OSError as exc:
        rep.err(path, f"cannot read: {exc}")
    return None


def need(d: dict, key: str, types, path: Path, rep: Report, ctx: str = "") -> bool:
    if key not in d or d[key] is None:
        rep.err(path, f"{ctx}missing required key '{key}'")
        return False
    if types is not None and not isinstance(d[key], types):
        tn = types.__name__ if isinstance(types, type) else "/".join(t.__name__ for t in types)
        rep.err(path, f"{ctx}key '{key}' must be {tn}, got {type(d[key]).__name__}")
        return False
    return True


def is_difficulty(v) -> bool:
    return isinstance(v, int) and not isinstance(v, bool) and 1 <= v <= 5


# --------------------------------------------------------------------------- front matter
def split_front_matter(text: str):
    if not text.startswith("---"):
        return None, text
    m = re.match(r"^---\s*\n(.*?)\n---\s*(\n|$)", text, re.S)
    if not m:
        return None, text
    return m.group(1), text[m.end():]


def requires_front_matter(path: Path) -> str | None:
    """Return 'full', 'light' or None for a Markdown file."""
    parts = path.resolve().relative_to(ROOT).parts
    if not parts:
        return None
    top = parts[0]
    name = path.name
    if top == "textbooks" and name == "README.md" and len(parts) == 4:
        return "full"                       # textbooks/<part>/<chapter>/README.md
    if top == "knowledge-base" and "scripts" not in parts and name != "README.md":
        return "full"
    if top in ("debugging-arena", "engineering-challenges") and name == "README.md" \
            and (path.parent / "challenge.yaml").exists():
        return "light"
    if top in ("firmware-labs", "hardware-labs") and name == "README.md" \
            and (path.parent / "lab.yaml").exists():
        return "light"
    return None


def check_markdown(path: Path, rep: Report) -> None:
    mode = requires_front_matter(path)
    try:
        text = path.read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError) as exc:
        rep.err(path, f"cannot read: {exc}")
        return
    raw, _body = split_front_matter(text)
    if raw is None:
        if mode:
            rep.err(path, "missing YAML front matter (see docs/CONVENTIONS.md §2)")
        return
    try:
        fm = yaml.safe_load(raw)
    except yaml.YAMLError as exc:
        rep.err(path, f"front matter YAML error: {exc}")
        return
    if not isinstance(fm, dict):
        rep.err(path, "front matter must be a mapping")
        return
    if "id" in fm:
        rep.claim_id(path, fm["id"], "front matter")
    if "type" in fm and fm["type"] not in FM_TYPES:
        rep.err(path, f"front matter type {fm['type']!r} not in {sorted(FM_TYPES)}")
    if "domain" in fm and fm["domain"] not in FM_DOMAINS:
        rep.err(path, f"front matter domain {fm['domain']!r} not in {sorted(FM_DOMAINS)}")
    if "difficulty" in fm and not is_difficulty(fm["difficulty"]):
        rep.err(path, "front matter difficulty must be an integer 1..5")
    for key in ("tags", "prerequisites", "next"):
        if key in fm and fm[key] is not None and not isinstance(fm[key], list):
            rep.err(path, f"front matter '{key}' must be a list")
    if mode:
        for key in ("id", "title", "type"):
            need(fm, key, str, path, rep, "front matter: ")
    if mode == "full":
        for key in ("domain", "tags"):
            need(fm, key, None, path, rep, "front matter: ")
        if fm.get("type") == "chapter":
            for key in ("difficulty", "prerequisites", "next", "verified", "status"):
                need(fm, key, None, path, rep, "front matter: ")
            rep.count("chapters")
            chapter_dir = path.parent
            for sib in ("exercises.md", "quiz.yaml", "flashcards.yaml", "interview.yaml", "lab.md"):
                if not (chapter_dir / sib).exists():
                    rep.warn(path, f"chapter is missing sibling '{sib}'")
            if not (chapter_dir / "solutions").is_dir():
                rep.warn(path, "chapter is missing 'solutions/' directory")
            for heading in ("## Learning objectives", "## Common mistakes", "## Summary", "## References"):
                if heading not in text:
                    rep.warn(path, f"chapter is missing section '{heading}'")
        elif path.resolve().relative_to(ROOT).parts[0] == "knowledge-base":
            rep.count("kb_notes")


# --------------------------------------------------------------------------- manifests
def check_quiz(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "quiz file must be a mapping")
        return
    if need(d, "quiz_id", str, path, rep):
        rep.claim_id(path, d["quiz_id"], "quiz")
    need(d, "title", str, path, rep)
    need(d, "source", str, path, rep)
    if not need(d, "questions", list, path, rep):
        return
    seen: set[str] = set()
    for i, q in enumerate(d["questions"]):
        ctx = f"question #{i + 1}: "
        if not isinstance(q, dict):
            rep.err(path, ctx + "must be a mapping")
            continue
        qid = q.get("id")
        if not isinstance(qid, str):
            rep.err(path, ctx + "missing string 'id'")
        elif qid in seen:
            rep.err(path, ctx + f"duplicate question id {qid!r}")
        else:
            seen.add(qid)
        need(q, "prompt", str, path, rep, ctx)
        need(q, "explanation", str, path, rep, ctx)
        qt = q.get("type")
        if qt not in QUIZ_TYPES:
            rep.err(path, ctx + f"type {qt!r} not in {sorted(QUIZ_TYPES)}")
            continue
        ans = q.get("answer")
        if "answer" not in q:
            rep.err(path, ctx + "missing 'answer'")
            continue
        if qt in ("mcq", "multi"):
            ch = q.get("choices")
            if not isinstance(ch, list) or len(ch) < 2:
                rep.err(path, ctx + "needs 'choices' list with >= 2 entries")
                continue
            if qt == "mcq":
                if not (isinstance(ans, int) and not isinstance(ans, bool) and 0 <= ans < len(ch)):
                    rep.err(path, ctx + "mcq 'answer' must be a valid 0-based index")
            else:
                if not (isinstance(ans, list) and ans and all(
                        isinstance(a, int) and not isinstance(a, bool) and 0 <= a < len(ch) for a in ans)):
                    rep.err(path, ctx + "multi 'answer' must be a non-empty list of valid indices")
        elif qt == "truefalse":
            if not isinstance(ans, bool):
                rep.err(path, ctx + "truefalse 'answer' must be true or false")
        elif qt == "short":
            ok = isinstance(ans, str) or (isinstance(ans, list) and ans and all(isinstance(a, (str, int, float)) for a in ans))
            if not ok:
                rep.err(path, ctx + "short 'answer' must be a string or list of accepted strings")
        elif qt == "numeric":
            if not (isinstance(ans, (int, float)) and not isinstance(ans, bool)):
                rep.err(path, ctx + "numeric 'answer' must be a number")
        if "difficulty" in q and not is_difficulty(q["difficulty"]):
            rep.err(path, ctx + "difficulty must be an integer 1..5")
    rep.count("quizzes")
    rep.count("quiz_questions", len(d["questions"]))


def check_flashcards(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "flashcards file must be a mapping")
        return
    if need(d, "deck_id", str, path, rep):
        rep.claim_id(path, d["deck_id"], "deck")
    need(d, "title", str, path, rep)
    if not need(d, "cards", list, path, rep):
        return
    seen: set[str] = set()
    for i, c in enumerate(d["cards"]):
        ctx = f"card #{i + 1}: "
        if not isinstance(c, dict):
            rep.err(path, ctx + "must be a mapping")
            continue
        cid = c.get("id")
        if not isinstance(cid, str):
            rep.err(path, ctx + "missing string 'id'")
        elif cid in seen:
            rep.err(path, ctx + f"duplicate card id {cid!r}")
        else:
            seen.add(cid)
        need(c, "front", str, path, rep, ctx)
        need(c, "back", str, path, rep, ctx)
    rep.count("decks")
    rep.count("flashcards", len(d["cards"]))


def check_interview(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "interview bank must be a mapping")
        return
    if need(d, "bank_id", str, path, rep):
        rep.claim_id(path, d["bank_id"], "bank")
    need(d, "title", str, path, rep)
    if need(d, "category", str, path, rep) and d["category"] not in IQ_CATEGORIES:
        rep.err(path, f"category {d['category']!r} not in {sorted(IQ_CATEGORIES)}")
    if not need(d, "questions", list, path, rep):
        return
    for i, q in enumerate(d["questions"]):
        ctx = f"question #{i + 1}: "
        if not isinstance(q, dict):
            rep.err(path, ctx + "must be a mapping")
            continue
        if need(q, "id", str, path, rep, ctx):
            rep.claim_id(path, q["id"], "interview question")
        need(q, "question", str, path, rep, ctx)
        need(q, "answer", str, path, rep, ctx)
        if need(q, "key_points", list, path, rep, ctx) and len(q["key_points"]) < 2:
            rep.err(path, ctx + "needs at least 2 key_points")
        if q.get("level") not in IQ_LEVELS:
            rep.err(path, ctx + f"level {q.get('level')!r} not in {sorted(IQ_LEVELS)}")
        if not is_difficulty(q.get("difficulty")):
            rep.err(path, ctx + "difficulty must be an integer 1..5")
        if "category" in q and q["category"] not in IQ_CATEGORIES:
            rep.err(path, ctx + f"category {q['category']!r} not valid")
    rep.count("interview_banks")
    rep.count("interview_questions", len(d["questions"]))


def check_commands(d: dict, path: Path, rep: Report, need_test: bool) -> None:
    cmds = d.get("commands")
    if cmds is None:
        if need_test:
            rep.err(path, "missing 'commands'")
        return
    if not isinstance(cmds, dict):
        rep.err(path, "'commands' must be a mapping")
        return
    if need_test and not isinstance(cmds.get("test"), str):
        rep.err(path, "commands.test (string) is required")
    for k, v in cmds.items():
        if not isinstance(v, str):
            rep.err(path, f"commands.{k} must be a string")


def check_challenge(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "challenge manifest must be a mapping")
        return
    base = path.parent
    if need(d, "id", str, path, rep):
        rep.claim_id(path, d["id"], "challenge")
    need(d, "title", str, path, rep)
    need(d, "summary", str, path, rep)
    kind = d.get("kind")
    if kind not in CHALLENGE_KINDS:
        rep.err(path, f"kind {kind!r} not in {sorted(CHALLENGE_KINDS)}")
    cat = d.get("category")
    if kind == "debugging" and cat not in DEBUG_CATEGORIES:
        rep.err(path, f"debugging category {cat!r} not in {sorted(DEBUG_CATEGORIES)}")
    if kind == "programming" and cat not in PROG_CATEGORIES:
        rep.err(path, f"programming category {cat!r} not in {sorted(PROG_CATEGORIES)}")
    if not is_difficulty(d.get("difficulty")):
        rep.err(path, "difficulty must be an integer 1..5")
    need(d, "language", str, path, rep)
    if not isinstance(d.get("estimated_minutes"), int):
        rep.err(path, "estimated_minutes must be an integer")
    check_commands(d, path, rep, need_test=(kind != "design"))
    files = d.get("files")
    if isinstance(files, dict):
        for f in files.get("editable", []) or []:
            if not (base / f).exists():
                rep.err(path, f"files.editable entry '{f}' does not exist")
    elif kind != "design":
        rep.err(path, "missing 'files' mapping with 'editable' list")
    if not (base / "README.md").exists():
        rep.err(path, "challenge has no README.md")
    hints = d.get("hints", "hints.md")
    hp = base / str(hints)
    if not hp.exists():
        rep.err(path, f"hints file '{hints}' does not exist")
    else:
        n = len(re.findall(r"^##\s+Hint\b", hp.read_text(encoding="utf-8", errors="replace"), re.M))
        if n < 3:
            rep.err(path, f"hints file has {n} '## Hint' sections; at least 3 required")
    sol = base / str(d.get("solution_dir", "solution"))
    if not sol.is_dir():
        rep.err(path, f"solution_dir '{sol.name}' does not exist")
    elif not (sol / "SOLUTION.md").exists():
        rep.err(path, "solution_dir has no SOLUTION.md")
    if isinstance(files, dict) and sol.is_dir() and kind != "design":
        overlay = [p for p in sol.rglob("*") if p.is_file() and p.name not in ("SOLUTION.md", "NOTES.md")]
        if not overlay:
            rep.err(path, "solution_dir contains no files to overlay (need fixed sources or a .patch)")
    rep.count(f"challenges_{kind}" if kind in CHALLENGE_KINDS else "challenges_other")


def check_lab(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "lab manifest must be a mapping")
        return
    base = path.parent
    if need(d, "id", str, path, rep):
        rep.claim_id(path, d["id"], "lab")
    need(d, "title", str, path, rep)
    track = d.get("track")
    if track not in ("hardware", "firmware"):
        rep.err(path, "track must be 'hardware' or 'firmware'")
    if not is_difficulty(d.get("difficulty")):
        rep.err(path, "difficulty must be an integer 1..5")
    need(d, "objectives", list, path, rep)
    need(d, "platforms", list, path, rep)
    val = d.get("validation")
    if not isinstance(val, dict) or "physically_validated" not in val:
        rep.err(path, "validation.physically_validated is required (be honest)")
    if track == "hardware":
        need(d, "bom", list, path, rep)
        need(d, "safety", list, path, rep)
        if not isinstance(d.get("simulation"), dict):
            rep.err(path, "hardware labs need a 'simulation' mapping (available: true/false, method)")
    check_commands(d, path, rep, need_test=(track == "firmware"))
    if not (base / "README.md").exists():
        rep.err(path, "lab has no README.md")
    if not (base / str(d.get("solution_dir", "solution"))).is_dir():
        rep.err(path, "lab has no solution directory")
    rep.count(f"labs_{track}" if track in ("hardware", "firmware") else "labs_other")


def check_assessment(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "assessment manifest must be a mapping")
        return
    if need(d, "id", str, path, rep):
        rep.claim_id(path, d["id"], "assessment")
    need(d, "title", str, path, rep)
    if d.get("level") not in ASSESS_LEVELS:
        rep.err(path, f"level {d.get('level')!r} not in {sorted(ASSESS_LEVELS)}")
    need(d, "domains", list, path, rep)
    if not isinstance(d.get("time_limit_minutes"), int):
        rep.err(path, "time_limit_minutes must be an integer")
    if need(d, "parts", list, path, rep):
        total = 0
        for i, p in enumerate(d["parts"]):
            if not isinstance(p, dict) or p.get("kind") not in ("quiz", "practical", "written", "oral"):
                rep.err(path, f"part #{i + 1}: kind must be quiz|practical|written|oral")
                continue
            ref = p.get("file") or p.get("dir")
            if ref and not (path.parent / ref).exists():
                rep.err(path, f"part #{i + 1}: '{ref}' does not exist")
            if isinstance(p.get("weight"), (int, float)):
                total += p["weight"]
        if total and abs(total - 100) > 0.01:
            rep.err(path, f"part weights sum to {total}, expected 100")
    rep.count("assessments")


def check_template(path: Path, rep: Report) -> None:
    d = load_yaml(path, rep)
    if not isinstance(d, dict):
        rep.err(path, "template manifest must be a mapping")
        return
    need(d, "name", str, path, rep)
    need(d, "title", str, path, rep)
    need(d, "description", str, path, rep)
    if not (path.parent / "skeleton").is_dir():
        rep.err(path, "template has no skeleton/ directory")
    if "variables" in d and not isinstance(d["variables"], list):
        rep.err(path, "'variables' must be a list")
    rep.count("templates")


# --------------------------------------------------------------------------- driver
def classify(path: Path):
    name = path.name
    parts = path.resolve().relative_to(ROOT).parts
    if name == "quiz.yaml" or name.endswith(".quiz.yaml"):
        return check_quiz
    if name == "flashcards.yaml" or name.endswith(".flashcards.yaml"):
        return check_flashcards
    if name == "interview.yaml" or (len(parts) >= 2 and parts[0] == "interview-preparation"
                                    and "question-bank" in parts and name.endswith((".yaml", ".yml"))):
        return check_interview
    if name == "challenge.yaml":
        return check_challenge
    if name == "lab.yaml":
        return check_lab
    if name == "assessment.yaml":
        return check_assessment
    if name == "template.yaml":
        return check_template
    if name.endswith(".md"):
        return check_markdown
    return None


def iter_files(targets: list[Path]):
    for t in targets:
        if t.is_file():
            yield t
            continue
        for p in sorted(t.rglob("*")):
            if not p.is_file():
                continue
            relparts = p.resolve().relative_to(ROOT).parts
            if any(part in SKIP_DIRS for part in relparts):
                continue
            yield p


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("paths", nargs="*", help="files or directories (default: whole repo)")
    ap.add_argument("--strict", action="store_true", help="treat warnings as errors")
    ap.add_argument("--quiet", action="store_true", help="print only the summary line")
    args = ap.parse_args(argv)

    targets = [Path(p).resolve() for p in args.paths] or [ROOT]
    for t in targets:
        if not t.exists():
            print(f"validate_content: no such path: {t}", file=sys.stderr)
            return 2
        try:
            t.relative_to(ROOT)
        except ValueError:
            print(f"validate_content: {t} is outside the repository", file=sys.stderr)
            return 2

    rep = Report()
    checked = 0
    for f in iter_files(targets):
        fn = classify(f)
        if fn is None:
            continue
        fn(f, rep)
        checked += 1

    if not args.quiet:
        for w in rep.warnings:
            print(f"WARN  {w}")
        for e in rep.errors:
            print(f"ERROR {e}")
    stats = ", ".join(f"{k}={v}" for k, v in sorted(rep.counts.items())) or "no content manifests found"
    print(f"validate_content: {checked} files checked, {len(rep.errors)} errors, "
          f"{len(rep.warnings)} warnings [{stats}]")
    if rep.errors or (args.strict and rep.warnings):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
