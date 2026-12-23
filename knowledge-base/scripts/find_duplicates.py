#!/usr/bin/env python3
"""Find duplicated ids, titles and aliases, and text that is nearly the same in two places.

Content is compared as sets of k-word shingles (runs of k consecutive words) of the prose:
front matter, code, headings and the "## Related" section are ignored.
  jaccard     = shared / all distinct shingles of both documents (similar documents)
  containment = shared / shingles of the smaller document (a note copied out of a chapter
                scores high here although its Jaccard score is tiny)
A pair is reported if either score reaches its threshold. Notes are compared with notes and
with textbook chapters; chapters are not compared with each other.

Usage:  python3 find_duplicates.py [--threshold J] [--containment C] [-k N] [--include-code]
                                   [--no-textbooks] [--textbooks DIR] [--vault DIR]
                                   [--top N] [--json] [--strict]
Exit status: 0; 1 for a duplicate id (or, with --strict, any finding); 2 = usage problem.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter
from pathlib import Path

import vaultlib as vl


def prose_words(body: str, include_code: bool = False) -> list[str]:
    text = body if include_code else vl.mask_code(body)
    kept, skipping = [], False
    for line in text.split("\n"):
        m = re.match(r"^ {0,3}(#{1,6})\s+(.*)", line)
        if m:
            if len(m[1]) <= 2:
                skipping = m[2].strip() == "Related"
            continue
        if not skipping:
            kept.append(line)
    return re.findall(r"[a-z0-9_+#]+(?:['’-][a-z0-9_]+)*", vl.plain_text("\n".join(kept)).casefold())


def shingles(words: list[str], k: int) -> set[str]:
    return {" ".join(words[i:i + k]) for i in range(len(words) - k + 1)}


def name_clashes(notes: list[vl.Note]) -> list[dict]:
    """Duplicate ids, titles and aliases (an alias may also clash with a title or file name)."""
    ids: dict[str, set[str]] = {}
    labels: dict[str, dict[str, set[str]]] = {}
    for note in notes:
        ids.setdefault(note.id, set()).add(note.rel)
        pairs = [("title", note.title), ("file name", note.stem)]
        pairs += [("alias", a) for a in vl.as_list(note.meta.get("aliases"))]
        for kind, value in pairs:
            key = " ".join(value.split()).casefold()
            if key:
                labels.setdefault(key, {}).setdefault(kind, set()).add(note.rel)
    out = [{"kind": "duplicate-id", "value": v, "files": sorted(f)}
           for v, f in ids.items() if len(f) > 1]
    for value, kinds in labels.items():
        files = set().union(*kinds.values())
        if len(files) < 2:
            continue
        if "alias" in kinds:
            out.append({"kind": "duplicate-alias", "value": value, "files": sorted(files)})
        elif len(kinds.get("title", ())) > 1:
            out.append({"kind": "duplicate-title", "value": value, "files": sorted(files)})
    return sorted(out, key=lambda d: (d["kind"] != "duplicate-id", d["kind"], d["value"]))


def similar_pairs(docs: list[tuple[str, bool, set[str]]], threshold: float,
                  containment: float) -> list[dict]:
    """docs = (label, is_note, shingles). Only pairs that share a shingle are ever compared."""
    where: dict[str, list[int]] = {}
    for i, (_, _, grams) in enumerate(docs):
        for gram in grams:
            where.setdefault(gram, []).append(i)
    shared: Counter = Counter()
    for members in where.values():
        for x, i in enumerate(members):
            for j in members[x + 1:]:
                if docs[i][1] or docs[j][1]:
                    shared[i, j] += 1
    out = []
    for (i, j), n in shared.items():
        a, b = len(docs[i][2]), len(docs[j][2])
        jac, con = n / (a + b - n), n / min(a, b)
        if jac >= threshold or con >= containment:
            out.append({"a": docs[i][0], "b": docs[j][0], "jaccard": round(jac, 3),
                        "containment": round(con, 3), "shared_shingles": n})
    return sorted(out, key=lambda p: (-max(p["jaccard"], p["containment"]), -p["jaccard"],
                                      p["a"], p["b"]))


def analyse(vault: Path, textbooks: Path | None, *, k: int = 5, threshold: float = 0.2,
            containment: float = 0.35, include_code: bool = False) -> dict:
    notes = vl.load_notes(vault)
    docs = []
    for note in notes:
        grams = shingles(prose_words(note.body, include_code), k)
        if grams:
            docs.append((note.rel, True, grams))
    n_notes, chapters = len(docs), 0
    if textbooks and textbooks.is_dir():
        for path in sorted(textbooks.glob("*/*/README.md")):
            chapter = vl.read_note(textbooks, path)
            grams = shingles(prose_words(chapter.body, include_code), k)
            if grams:
                docs.append((f"{textbooks.name}/{chapter.rel}", False, grams))
                chapters += 1
    return {"notes": n_notes, "chapters": chapters, "names": name_clashes(notes),
            "similar": similar_pairs(docs, threshold, containment)}


def main(argv: list[str] | None = None) -> int:
    def fraction(text: str) -> float:
        value = float(text)
        if not 0 < value <= 1:
            raise argparse.ArgumentTypeError("must be in (0, 1]")
        return value

    def positive(text: str) -> int:
        value = int(text)
        if value < 1:
            raise argparse.ArgumentTypeError("must be >= 1")
        return value

    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--threshold", type=fraction, default=0.2, help="Jaccard (default 0.2)")
    ap.add_argument("--containment", type=fraction, default=0.35, help="default 0.35")
    ap.add_argument("-k", type=positive, default=5, help="words per shingle (default 5)")
    ap.add_argument("--include-code", action="store_true", help="compare code blocks too")
    ap.add_argument("--no-textbooks", action="store_true")
    ap.add_argument("--textbooks", type=Path, help="default: <vault>/../textbooks")
    ap.add_argument("--vault", type=Path, default=vl.DEFAULT_VAULT, help="vault root")
    ap.add_argument("--top", type=positive, help="show only the N most similar pairs")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--strict", action="store_true", help="exit 1 on any finding")
    args = ap.parse_args(argv)
    vault = args.vault.resolve()
    if not vault.is_dir():
        ap.error(f"vault {vault} is not a directory")
    books = None if args.no_textbooks else (args.textbooks or vault.parent / "textbooks")
    result = analyse(vault, books, k=args.k, threshold=args.threshold,
                     containment=args.containment, include_code=args.include_code)
    found = len(result["names"]) + len(result["similar"])
    if args.top:
        result["similar"] = result["similar"][: args.top]

    if args.json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        for d in result["names"]:
            print(f"{d['kind']}: '{d['value']}' in {', '.join(d['files'])}")
        for rank, p in enumerate(result["similar"], 1):
            print(f"{rank:3}. jaccard {p['jaccard']:.2f}  containment {p['containment']:.2f}  "
                  f"{p['a']}  <->  {p['b']}")
        print(f"find_duplicates: {result['notes']} notes, {result['chapters']} chapters, "
              f"{found} findings")
    bad_id = any(d["kind"] == "duplicate-id" for d in result["names"])
    return 1 if bad_id or (args.strict and found) else 0


if __name__ == "__main__":
    sys.exit(main())
