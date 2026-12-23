#!/usr/bin/env python3
"""Generate MASTER_INDEX.md - the map of everything in the repository.

The index is derived from the tree itself (front matter and manifests), so it never drifts from
the content and needs no hand editing. Run it after adding or changing content:

    python3 scripts/build_master_index.py            # rewrite MASTER_INDEX.md
    python3 scripts/build_master_index.py --check    # exit 1 if MASTER_INDEX.md is out of date
    python3 scripts/build_master_index.py --stats    # print only the counts (JSON)

Requires PyYAML. Reads only; writes exactly one file (MASTER_INDEX.md in the repository root).
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

try:
    import yaml
except ImportError:  # pragma: no cover
    print("build_master_index: PyYAML is required (pip install pyyaml)", file=sys.stderr)
    sys.exit(2)

ROOT = Path(__file__).resolve().parent.parent
SKIP = {".git", "third_party", "node_modules", ".venv", "venv", "build", "__pycache__",
        ".pytest_cache", "dist", "skeleton", "quarantine"}
FM_RE = re.compile(r"\A---\s*\n(.*?)\n---\s*\n", re.S)

TOP_LEVEL = [
    ("personal-context", "Who this repository is for: portable profile, plans, preferences, AI instructions"),
    ("textbooks", "The seven-part personal computer-engineering textbook"),
    ("knowledge-base", "Obsidian-compatible lookup notes, reference sheets, procedures, glossaries"),
    ("reusable-libraries", "Tested C and C++ building blocks with documentation"),
    ("project-templates", "Project skeletons used by `eng new`"),
    ("firmware-labs", "Firmware labs that run without hardware (host or QEMU), with automated checks"),
    ("hardware-labs", "Bench labs with BOM, wiring, simulation alternatives"),
    ("debugging-arena", "Verified debugging challenges with hints and separate solutions"),
    ("engineering-challenges", "Original engineering programming challenges with tests"),
    ("assessments", "Diagnostic to advanced assessments, rubrics, competency checklist"),
    ("interview-preparation", "Question banks, mock-interview system, study plans"),
    ("career-development", "Internship timeline, company research, accomplishment database"),
    ("flagship-projects", "SENTINEL engineering documentation, simulators and harnesses"),
    ("homelab", "Infrastructure-as-documentation for the home server"),
    ("engineering-cli", "The `eng` command-line toolkit and shared core library"),
    ("training-platform", "The local-first web application"),
    ("engineering-tools", "Stand-alone productivity tools"),
    ("academic-resources", "Course companions for the degree plan"),
    ("datasheet-index", "Index of datasheets and reference documents (metadata, not PDFs)"),
    ("research", "Reading lists and notes on primary sources"),
    ("automation", "Scheduled jobs, hooks and CI definitions"),
    ("scripts", "Validation, verification and index generators"),
    ("tests", "Cross-cutting test suites"),
    ("docs", "Conventions, contracts and repository-level documentation"),
    ("third_party", "Vendored or fetched third-party sources with their licences"),
]


def walk(base: Path, name: str):
    if not base.is_dir():
        return
    for p in sorted(base.rglob(name)):
        rel = p.relative_to(ROOT).parts
        if any(part in SKIP for part in rel):
            continue
        yield p


def front_matter(path: Path) -> dict:
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return {}
    m = FM_RE.match(text)
    if not m:
        return {}
    try:
        data = yaml.safe_load(m.group(1))
    except yaml.YAMLError:
        return {}
    return data if isinstance(data, dict) else {}


def load_yaml(path: Path):
    try:
        return yaml.safe_load(path.read_text(encoding="utf-8", errors="replace"))
    except (OSError, yaml.YAMLError):
        return None


def count_list(path: Path, key: str) -> int:
    data = load_yaml(path) if path.is_file() else None
    if isinstance(data, dict) and isinstance(data.get(key), list):
        return len(data[key])
    return 0


def rel(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def md_escape(text) -> str:
    return str(text).replace("|", "\\|").replace("\n", " ").strip()


def collect() -> dict:
    info: dict = {"stats": Counter()}
    stats = info["stats"]

    # ---- textbook -------------------------------------------------------------------------
    parts = []
    tb = ROOT / "textbooks"
    if tb.is_dir():
        for part_dir in sorted(p for p in tb.iterdir() if p.is_dir() and p.name not in SKIP):
            chapters = []
            for ch in sorted(p for p in part_dir.iterdir() if p.is_dir()):
                readme = ch / "README.md"
                if not readme.is_file():
                    continue
                fm = front_matter(readme)
                words = len(readme.read_text(encoding="utf-8", errors="replace").split())
                row = {
                    "id": fm.get("id", ch.name), "title": fm.get("title", ch.name),
                    "status": fm.get("status", "?"), "path": rel(readme), "words": words,
                    "quiz": count_list(ch / "quiz.yaml", "questions"),
                    "cards": count_list(ch / "flashcards.yaml", "cards"),
                    "interview": count_list(ch / "interview.yaml", "questions"),
                    "lab": (ch / "lab.md").is_file(),
                    "exercises": (ch / "exercises.md").is_file(),
                }
                chapters.append(row)
                stats["chapters"] += 1
                stats["chapters_reviewed"] += 1 if row["status"] == "reviewed" else 0
                stats["chapter_words"] += words
                stats["quiz_questions"] += row["quiz"]
                stats["flashcards"] += row["cards"]
                stats["chapter_interview_questions"] += row["interview"]
            if chapters:
                parts.append({"dir": part_dir.name, "chapters": chapters})
    info["parts"] = parts

    # ---- knowledge base --------------------------------------------------------------------
    kb = defaultdict(int)
    for p in walk(ROOT / "knowledge-base", "*.md"):
        parts_ = p.relative_to(ROOT / "knowledge-base").parts
        if p.name == "README.md" and len(parts_) == 1:
            continue
        kb[parts_[0] if len(parts_) > 1 else "(root)"] += 1
        stats["kb_notes"] += 1
    info["kb"] = dict(sorted(kb.items()))

    # ---- libraries -------------------------------------------------------------------------
    libs = []
    for lang in ("c", "cpp"):
        base = ROOT / "reusable-libraries" / lang
        if not base.is_dir():
            continue
        for d in sorted(p for p in base.iterdir() if p.is_dir()):
            readme = d / "README.md"
            if not readme.is_file():
                continue
            fm = front_matter(readme)
            libs.append({"name": f"{lang}/{d.name}", "title": fm.get("title", d.name), "path": rel(readme),
                         "tests": any((d / "tests").glob("*")) if (d / "tests").is_dir() else False})
            stats["libraries"] += 1
    info["libs"] = libs

    # ---- challenges ------------------------------------------------------------------------
    def challenges(base_name: str, stat_key: str):
        rows = []
        for m in walk(ROOT / base_name, "challenge.yaml"):
            if "solution" in m.relative_to(ROOT).parts:
                continue
            data = load_yaml(m)
            if not isinstance(data, dict):
                continue
            rows.append({"id": data.get("id", m.parent.name), "title": data.get("title", ""),
                         "category": data.get("category", "?"), "difficulty": data.get("difficulty", "?"),
                         "language": data.get("language", "?"), "path": rel(m.parent / "README.md")})
            stats[stat_key] += 1
        return rows
    info["arena"] = challenges("debugging-arena", "debugging_challenges")
    info["prog"] = challenges("engineering-challenges", "programming_challenges")

    # ---- labs ------------------------------------------------------------------------------
    labs = []
    for base_name in ("firmware-labs", "hardware-labs"):
        for m in walk(ROOT / base_name, "lab.yaml"):
            if "solution" in m.relative_to(ROOT).parts:
                continue
            data = load_yaml(m)
            if not isinstance(data, dict):
                continue
            val = data.get("validation") or {}
            labs.append({"id": data.get("id", m.parent.name), "title": data.get("title", ""),
                         "track": data.get("track", base_name.split("-")[0]),
                         "difficulty": data.get("difficulty", "?"),
                         "simulated": bool(val.get("simulated")),
                         "physical": bool(val.get("physically_validated")),
                         "path": rel(m.parent / "README.md")})
            stats[f"{base_name.split('-')[0]}_labs"] += 1
    info["labs"] = labs

    # ---- assessments -----------------------------------------------------------------------
    assessments = []
    for m in walk(ROOT / "assessments", "assessment.yaml"):
        data = load_yaml(m)
        if isinstance(data, dict):
            assessments.append({"id": data.get("id", m.parent.name), "title": data.get("title", ""),
                                "level": data.get("level", "?"), "path": rel(m.parent / "README.md")})
            stats["assessments"] += 1
    info["assessments"] = assessments

    # ---- interview banks -------------------------------------------------------------------
    banks = []
    qb = ROOT / "interview-preparation" / "question-bank"
    if qb.is_dir():
        for p in sorted(list(qb.rglob("*.yaml")) + list(qb.rglob("*.yml"))):
            data = load_yaml(p)
            if isinstance(data, dict) and isinstance(data.get("questions"), list):
                banks.append({"id": data.get("bank_id", p.stem), "title": data.get("title", p.stem),
                              "category": data.get("category", "?"), "n": len(data["questions"]), "path": rel(p)})
                stats["bank_interview_questions"] += len(data["questions"])
    info["banks"] = banks

    # ---- templates -------------------------------------------------------------------------
    templates = []
    for m in walk(ROOT / "project-templates", "template.yaml"):
        data = load_yaml(m)
        if isinstance(data, dict):
            templates.append({"name": data.get("name", m.parent.name), "title": data.get("title", ""),
                              "description": data.get("description", ""), "path": rel(m.parent / "README.md")})
            stats["templates"] += 1
    info["templates"] = templates

    # ---- generic documents per top-level directory --------------------------------------------
    docs = defaultdict(list)
    for name in ("personal-context", "flagship-projects", "homelab", "career-development",
                 "academic-resources", "research", "engineering-tools", "interview-preparation",
                 "assessments", "docs", "automation", "datasheet-index"):
        base = ROOT / name
        for p in walk(base, "*.md"):
            relp = p.relative_to(base).parts
            if len(relp) > 3:
                continue          # keep the index readable: three levels deep at most
            fm = front_matter(p)
            docs[name].append({"title": fm.get("title") or p.stem, "path": rel(p)})
    info["docs"] = docs
    stats["markdown_files"] = sum(1 for _ in walk(ROOT, "*.md"))
    return info


def render(info: dict) -> str:
    s = info["stats"]
    out: list[str] = []
    w = out.append
    w("---")
    w("id: master-index")
    w("title: Master index")
    w("type: doc")
    w("domain: meta")
    w("tags: [index, generated]")
    w("---")
    w("")
    w("# Engineering OS - master index")
    w("")
    w("> Generated by `python3 scripts/build_master_index.py` from front matter and manifests.")
    w("> Do not edit by hand - edit the content and regenerate (`make index`).")
    w("")
    w("## At a glance")
    w("")
    w("| What | Count |")
    w("|---|---|")
    total_iq = s["chapter_interview_questions"] + s["bank_interview_questions"]
    rows = [
        ("Textbook chapters written", f"{s['chapters']} of 94 ({s['chapters_reviewed']} technically reviewed)"),
        ("Words of chapter text (including code)", f"{s['chapter_words']:,}"),
        ("Quiz questions", s["quiz_questions"]),
        ("Flashcards", s["flashcards"]),
        ("Interview questions (chapter banks + question bank)", f"{total_iq} ({s['chapter_interview_questions']} + {s['bank_interview_questions']})"),
        ("Knowledge-base notes", s["kb_notes"]),
        ("Reusable libraries", s["libraries"]),
        ("Debugging challenges", s["debugging_challenges"]),
        ("Programming challenges", s["programming_challenges"]),
        ("Firmware labs / hardware labs", f"{s['firmware_labs']} / {s['hardware_labs']}"),
        ("Assessments", s["assessments"]),
        ("Project templates", s["templates"]),
        ("Markdown files", s["markdown_files"]),
    ]
    for k, v in rows:
        w(f"| {k} | {v} |")
    w("")
    w("Counts describe what exists in the tree. They say nothing about quality or verification -")
    w("see `PROGRESS.md` for what was actually built, run and reviewed.")
    w("")
    w("## Top-level map")
    w("")
    w("| Directory | What it is |")
    w("|---|---|")
    for name, desc in TOP_LEVEL:
        if (ROOT / name).is_dir():
            readme = ROOT / name / "README.md"
            link = f"[`{name}/`]({name}/README.md)" if readme.is_file() else f"`{name}/`"
            w(f"| {link} | {desc} |")
    w("")

    if info["parts"]:
        w("## Textbook")
        w("")
        w("Full table of contents with every planned chapter: [textbooks/TABLE_OF_CONTENTS.md](textbooks/TABLE_OF_CONTENTS.md).")
        w("")
        for part in info["parts"]:
            w(f"### {part['dir']}")
            w("")
            w("| Chapter | Status | Words | Quiz | Cards | Interview | Lab |")
            w("|---|---|---|---|---|---|---|")
            for c in part["chapters"]:
                w(f"| [{md_escape(c['title'])}]({c['path']}) | {c['status']} | {c['words']:,} | {c['quiz']} | "
                  f"{c['cards']} | {c['interview']} | {'yes' if c['lab'] else '-'} |")
            w("")

    if info["kb"]:
        w("## Knowledge base")
        w("")
        w("Entry point: [knowledge-base/00-maps/HOME.md](knowledge-base/00-maps/HOME.md) (open the folder as an Obsidian vault).")
        w("")
        w("| Folder | Notes |")
        w("|---|---|")
        for folder, n in info["kb"].items():
            w(f"| `{folder}` | {n} |")
        w("")

    if info["libs"]:
        w("## Reusable libraries")
        w("")
        w("| Library | Description | Tests |")
        w("|---|---|---|")
        for lib in info["libs"]:
            w(f"| [`{lib['name']}`]({lib['path']}) | {md_escape(lib['title'])} | {'yes' if lib['tests'] else '-'} |")
        w("")

    for key, title, base in (("arena", "Debugging arena", "debugging-arena"),
                             ("prog", "Engineering programming challenges", "engineering-challenges")):
        rows_ = info[key]
        if not rows_:
            continue
        w(f"## {title}")
        w("")
        by_cat = Counter(r["category"] for r in rows_)
        by_diff = Counter(str(r["difficulty"]) for r in rows_)
        w(f"{len(rows_)} challenges. By difficulty: " +
          ", ".join(f"{d}: {n}" for d, n in sorted(by_diff.items())) + ".")
        w("")
        w("| Category | Challenges |")
        w("|---|---|")
        for cat, n in sorted(by_cat.items()):
            w(f"| {cat} | {n} |")
        w("")
        idx = ROOT / base / "challenges" / "INDEX.md"
        if idx.is_file():
            w(f"Full list: [{base}/challenges/INDEX.md]({base}/challenges/INDEX.md).")
            w("")

    if info["labs"]:
        w("## Labs")
        w("")
        w("| Lab | Track | Difficulty | Simulated | Physically validated |")
        w("|---|---|---|---|---|")
        for lab in info["labs"]:
            w(f"| [{md_escape(lab['title'])}]({lab['path']}) | {lab['track']} | {lab['difficulty']} | "
              f"{'yes' if lab['simulated'] else 'no'} | {'yes' if lab['physical'] else 'no'} |")
        w("")

    if info["assessments"]:
        w("## Assessments")
        w("")
        w("| Assessment | Level |")
        w("|---|---|")
        for a in info["assessments"]:
            w(f"| [{md_escape(a['title'])}]({a['path']}) | {a['level']} |")
        w("")

    if info["banks"]:
        w("## Interview question bank")
        w("")
        w("| Bank | Category | Questions |")
        w("|---|---|---|")
        for b in info["banks"]:
            w(f"| [{md_escape(b['title'])}]({b['path']}) | {b['category']} | {b['n']} |")
        w("")

    if info["templates"]:
        w("## Project templates")
        w("")
        w("| Template | Description |")
        w("|---|---|")
        for t in info["templates"]:
            w(f"| [`{t['name']}`]({t['path']}) | {md_escape(t['description'] or t['title'])} |")
        w("")

    for name, items in info["docs"].items():
        if not items:
            continue
        w(f"## Documents in `{name}/`")
        w("")
        for d in items:
            w(f"- [{md_escape(d['title'])}]({d['path']})")
        w("")
    return "\n".join(out).rstrip() + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true", help="do not write; exit 1 if the index is stale")
    ap.add_argument("--stats", action="store_true", help="print counts as JSON and exit")
    args = ap.parse_args()
    info = collect()
    if args.stats:
        print(json.dumps(dict(sorted(info["stats"].items())), indent=2))
        return 0
    text = render(info)
    target = ROOT / "MASTER_INDEX.md"
    if args.check:
        current = target.read_text(encoding="utf-8") if target.is_file() else ""
        if current != text:
            print("MASTER_INDEX.md is out of date: run python3 scripts/build_master_index.py")
            return 1
        print("MASTER_INDEX.md is up to date")
        return 0
    target.write_text(text, encoding="utf-8")
    print(f"wrote {target.relative_to(ROOT)}: " + ", ".join(f"{k}={v}" for k, v in sorted(info['stats'].items())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
