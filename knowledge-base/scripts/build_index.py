#!/usr/bin/env python3
"""Generate the vault index for people (INDEX.md) and for local retrieval tools.

Writes, under the vault root:
  INDEX.md            notes by directory, plus planned notes that are not written yet
  _meta/index.json    one record per note (metadata, links, backlinks, headings)
  _meta/chunks.jsonl  one record per heading-level section, ready to embed

Output depends only on the vault content (no timestamps), so --check can detect staleness.

Usage:  python3 build_index.py [--check] [--vault DIR]
Exit status: 0 = written / up to date, 1 = --check found stale files, 2 = usage problem.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

import vaultlib as vl

OUTPUTS = ("INDEX.md", "_meta/index.json", "_meta/chunks.jsonl")
_ABBREVIATION = re.compile(r"\b(e\.g|i\.e|vs|etc|cf|approx)\.$", re.I)


def word_count(body: str) -> int:
    """Words outside code blocks, inline code and comments."""
    return len(re.findall(r"\b[\w'’-]+\b", vl.plain_text(vl.mask_code(body))))


def summary(note: vl.Note, limit: int = 160) -> str:
    """Front matter ``summary`` if present, else the first sentence of the first prose paragraph."""
    text = " ".join(str(note.meta.get("summary") or "").split())
    if not text:
        paragraph: list[str] = []
        body = re.sub(r"<!--.*?-->", "", vl.mask_fences(note.body), flags=re.S)
        for raw in body.split("\n"):
            line = raw.strip()
            if not line or line.startswith(("#", "|", "---", "![")):
                if paragraph:
                    break
                continue
            if paragraph and re.match(r"([-*+]|\d+\.)\s", line):
                break
            paragraph.append(re.sub(r"^(>\s*(\[![\w-]+\][+-]?\s*)?|[-*+]\s+|\d+\.\s+)", "", line))
        text = vl.outside_code(" ".join(paragraph), lambda t: re.sub(
            r"\*\*|(?<![\w*])\*(?=\S)|(?<=\S)\*(?![\w*])", "", vl.plain_text(t)))
        text = " ".join(text.split())
        sentence = ""
        for piece in re.split(r"(?<=[.!?])\s+(?=[A-Z0-9`(\"])", text):
            sentence = f"{sentence} {piece}".strip()
            if not _ABBREVIATION.search(sentence) and len(sentence) > 25:
                break
        text = sentence
    if len(text) > limit:
        text = text[:limit].rsplit(" ", 1)[0].rstrip(",;:") + "…"
        if text.count("`") % 2:  # do not leave an unterminated code span
            text = text[: text.rfind("`")].rstrip() + "…"
    return text


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9+]+", "-", text.casefold()).strip("-") or "section"


def chunks(note: vl.Note) -> list[dict]:
    """Split a note at every heading; sections with no text of their own are skipped."""
    lines = note.body.split("\n")
    marks = [(-1, 0, "")] + vl.headings(note.body)
    stack: list[tuple[int, str]] = []
    seen: dict[str, int] = {}
    out = []
    for n, (start, level, heading) in enumerate(marks):
        end = marks[n + 1][0] if n + 1 < len(marks) else len(lines)
        if level:
            while stack and stack[-1][0] >= level:
                stack.pop()
            stack.append((level, vl.plain_text(heading)))
        section = lines[start + 1:end]
        # Links become their labels in prose; code is left exactly as written.
        masked = vl.mask_fences("\n".join(section)).split("\n")
        text = "\n".join(vl.outside_code(s, vl.plain_text) if m == s else s
                         for s, m in zip(section, masked))
        text = re.sub(r"<!--.*?-->", "", text, flags=re.S).strip()
        if not text:
            continue
        path = [h for _, h in stack] or [note.title]
        base = f"{note.id}#{'/'.join(slug(h) for h in path)}" if level else f"{note.id}#_preamble"
        seen[base] = seen.get(base, 0) + 1
        ident = base if seen[base] == 1 else f"{base}-{seen[base]}"
        out.append({"id": ident, "note_id": note.id, "heading_path": path, "text": text})
    return out


def records(notes: list[vl.Note]) -> list[dict]:
    names = vl.by_name(notes)
    out, backlinks = [], {n.rel: set() for n in notes}
    for note in notes:
        outbound, unresolved = set(), set()
        for link in note.wikilinks():
            if not link.target:
                continue
            found = vl.resolve(link, names)
            if len(found) != 1:
                unresolved.add(link.target)
            elif found[0] is not note:
                outbound.add(found[0].id)
                backlinks[found[0].rel].add(note.id)
        out.append({
            "id": note.id, "title": note.title, "type": note.type,
            "domain": str(note.meta.get("domain") or ""),
            "tags": vl.as_list(note.meta.get("tags")),
            "aliases": vl.as_list(note.meta.get("aliases")),
            "path": note.rel, "words": word_count(note.body), "summary": summary(note),
            "outbound_links": sorted(outbound), "unresolved_links": sorted(unresolved),
            "headings": [t for _, _, t in vl.headings(note.body)],
        })
    for note, record in zip(notes, out):
        record["backlinks"] = sorted(backlinks[note.rel])
    return out


def index_markdown(recs: list[dict], missing: list[vl.Planned]) -> str:
    def cell(text: str) -> str:
        return re.sub(r"(?<!\\)\|", r"\\|", text).replace("[[", "[\u200b[")

    groups: dict[str, list[dict]] = {}
    for r in recs:
        folder = r["path"].rpartition("/")[0] or "(vault root)"
        groups.setdefault(folder, []).append(r)
    out = ["---", "id: kb-index", "title: Knowledge Base Index", "type: doc", "domain: meta",
           "tags: [index, generated]", "---", "", "# Knowledge Base Index", "",
           "Generated by `scripts/build_index.py`; do not edit by hand.", "",
           f"{len(recs)} notes written, {len(missing)} planned and not yet written."]
    for folder in sorted(groups):
        out += ["", f"## {folder}", "", "| Note | Type | Tags | Summary |", "|---|---|---|---|"]
        for r in sorted(groups[folder], key=lambda r: r["path"]):
            label = cell(r["title"]).replace("[", "\\[").replace("]", "\\]")
            out.append(f"| [{label}]({r['path'].replace(' ', '%20')}) | {cell(r['type'])} | "
                       f"{cell(', '.join(r['tags']))} | {cell(r['summary'])} |")
    if missing:
        out += ["", "## Planned but not written", "",
                f"Listed in `{vl.MANIFEST_REL}`; no file exists yet.", ""]
        folders: dict[str, list[str]] = {}
        for p in missing:
            folders.setdefault(p.dir, []).append(p.name)
        out += [f"- **{folder}** ({len(v)}): {', '.join(sorted(v))}"
                for folder, v in sorted(folders.items())]
    return "\n".join(out) + "\n"


def generate(vault: Path) -> tuple[dict[str, str], list[str]]:
    """Return ({relative output path: content}, warnings)."""
    notes = vl.load_notes(vault)
    planned, problem = vl.load_manifest(vault)
    warnings = [problem] if problem else []
    warnings += [f"{n.rel}: {n.problem}" for n in notes if n.problem]
    recs = records(notes)
    written = {n.key for n in notes}
    missing = sorted((p for k, p in planned.items() if k not in written),
                     key=lambda p: (p.dir, p.name))
    index = {"schema_version": 1, "note_count": len(recs),
             "planned_missing": [{"id": f"kb-{p.name.lower()}", "dir": p.dir} for p in missing],
             "notes": recs}
    lines = [json.dumps(c, ensure_ascii=False) for n in notes for c in chunks(n)]
    return {
        "INDEX.md": index_markdown(recs, missing),
        "_meta/index.json": json.dumps(index, indent=1, ensure_ascii=False) + "\n",
        "_meta/chunks.jsonl": "".join(line + "\n" for line in lines),
    }, warnings


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="write nothing; fail if files are stale")
    ap.add_argument("--vault", type=Path, default=vl.DEFAULT_VAULT, help="vault root")
    args = ap.parse_args(argv)
    vault = args.vault.resolve()
    if not vault.is_dir():
        ap.error(f"vault {vault} is not a directory")
    files, warnings = generate(vault)
    for w in warnings:
        print(f"warning: {w}", file=sys.stderr)

    stale = []
    for rel in OUTPUTS:
        path = vault / rel
        data = files[rel].encode("utf-8")
        current = path.read_bytes() if path.is_file() else None
        if current == data:
            continue
        stale.append(rel)
        if not args.check:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    if args.check:
        print("build_index: stale: " + ", ".join(stale) if stale else "build_index: up to date")
        return 1 if stale else 0
    print(f"build_index: {files['_meta/chunks.jsonl'].count(chr(10))} chunks; "
          + (f"wrote {', '.join(stale)}" if stale else "already up to date"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
