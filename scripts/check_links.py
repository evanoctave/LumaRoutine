#!/usr/bin/env python3
"""Check internal links in every Markdown file of the repository.

* Relative Markdown links  [text](path/to/file.md#anchor)  -> the target file must exist.
* Obsidian wikilinks  [[note-name]] / [[note-name|label]] / [[note-name#heading]]  inside
  knowledge-base/ -> a note with that file name must exist somewhere in the vault.

External links (http, https, mailto) are not fetched: the repository must be checkable offline.

Usage:  python3 scripts/check_links.py [PATH ...]      (default: whole repository)
Exit status: 0 = no broken links, 1 = broken links found.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parent.parent
SKIP_DIRS = {".git", "third_party", "node_modules", ".venv", "venv", "build", "__pycache__", "skeleton"}
MD_LINK = re.compile(r"(?<!\!)\[(?:[^\]\[]|\[[^\]]*\])*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
IMG_LINK = re.compile(r"\!\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
WIKILINK = re.compile(r"\[\[([^\]\|#]+)(?:#[^\]\|]*)?(?:\|[^\]]*)?\]\]")
FENCE = re.compile(r"^(```|~~~)")


def strip_code(text: str) -> str:
    """Remove fenced code blocks and inline code so links inside code are ignored."""
    out, in_fence = [], False
    for line in text.splitlines():
        if FENCE.match(line.strip()):
            in_fence = not in_fence
            out.append("")
            continue
        out.append("" if in_fence else re.sub(r"`[^`\n]*`", "", line))
    return "\n".join(out)


def md_files(targets: list[Path]):
    for t in targets:
        if t.is_file() and t.suffix == ".md":
            yield t
        elif t.is_dir():
            for p in sorted(t.rglob("*.md")):
                if not any(part in SKIP_DIRS for part in p.resolve().relative_to(ROOT).parts):
                    yield p


def main(argv: list[str]) -> int:
    targets = [Path(a).resolve() for a in argv] or [ROOT]
    vault = ROOT / "knowledge-base"
    notes = {p.stem.lower() for p in vault.rglob("*.md")} if vault.is_dir() else set()
    broken: list[str] = []
    n_links = 0
    for md in md_files(targets):
        try:
            text = strip_code(md.read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError) as exc:
            broken.append(f"{md.relative_to(ROOT)}: cannot read ({exc})")
            continue
        for lineno, line in enumerate(text.splitlines(), 1):
            for m in list(MD_LINK.finditer(line)) + list(IMG_LINK.finditer(line)):
                target = m.group(1).strip("<>")
                if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target) or target.startswith("#"):
                    continue
                n_links += 1
                path_part = unquote(target.split("#", 1)[0].split("?", 1)[0])
                if not path_part:
                    continue
                dest = (ROOT / path_part.lstrip("/")) if path_part.startswith("/") else (md.parent / path_part)
                if not dest.exists():
                    broken.append(f"{md.relative_to(ROOT)}:{lineno}: broken link -> {target}")
            if vault in md.resolve().parents:
                for m in WIKILINK.finditer(line):
                    n_links += 1
                    name = m.group(1).strip().split("/")[-1].lower()
                    if name.endswith(".md"):
                        name = name[:-3]
                    if name not in notes:
                        broken.append(f"{md.relative_to(ROOT)}:{lineno}: unresolved wikilink [[{m.group(1)}]]")
    for b in broken:
        print(b)
    print(f"check_links: {n_links} internal links checked, {len(broken)} broken")
    return 1 if broken else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
