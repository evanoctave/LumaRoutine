#!/usr/bin/env python3
"""Check names, ids, links and structure of the knowledge-base vault.

Errors:   unknown or ambiguous [[wikilink]], duplicate file name, id != kb-<file name>,
          bad front matter, missing "## Related" (maps, glossaries, templates exempt),
          note linked from no map in 00-maps/, broken relative Markdown link.
Warnings: link to a note that is planned in _meta/vault-manifest.yaml but not written yet,
          note whose map is planned but not written, note absent from the manifest,
          "## Related" without a wikilink, link to a heading that does not exist.

Usage:  python3 validate_links.py [PATH ...] [--strict] [--json] [--vault DIR]
PATHs (files or folders inside the vault) limit what is reported, not what links can reach.
Exit status: 0 = no errors, 1 = errors, 2 = usage problem.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from urllib.parse import unquote

import vaultlib as vl

ATTACHMENT = re.compile(r"\.(png|jpe?g|gif|svg|webp|pdf|canvas)$", re.I)
STRICT_KINDS = {"planned-link", "map-not-written"}


def check(vault: Path, strict: bool = False) -> tuple[list[dict], int, int]:
    """Return (findings, number of files, number of links checked) for the whole vault."""
    notes = vl.load_notes(vault, templates=True)
    names = vl.by_name(notes)
    planned, manifest_problem = vl.load_manifest(vault)
    findings: list[dict] = []
    n_links = 0

    def add(level: str, kind: str, rel: str, line: int, message: str, target: str = "") -> None:
        if strict and kind in STRICT_KINDS:
            level = "error"
        entry = {"level": level, "kind": kind, "file": rel, "line": line, "message": message}
        if target:
            entry["target"] = target
        findings.append(entry)

    if manifest_problem:
        add("error", "manifest", vl.MANIFEST_REL, 0, manifest_problem)

    for same in names.values():
        for note in same[1:]:
            add("error", "duplicate-name", note.rel, 0,
                f"file name '{note.stem}' is also used by {same[0].rel}")

    mapped: set[str] = set()  # rel paths of notes that at least one map links to
    for note in notes:
        heads = vl.headings(note.body)
        links = note.wikilinks()
        if note.problem:
            add("error", "front-matter", note.rel, 1, note.problem)
        elif str(note.meta.get("id")) != note.expected_id:
            add("error", "id-mismatch", note.rel, 1,
                f"id is {note.meta.get('id')!r}, expected '{note.expected_id}'")

        for link in links:
            n_links += 1
            label = link.target or note.stem
            if ATTACHMENT.search(link.target):
                if not any(vault.rglob(Path(link.target).name)):
                    add("error", "unknown-link", note.rel, link.line,
                        f"attachment [[{link.target}]] does not exist", link.target)
                continue
            if not link.target:
                found = [note]
            elif link.target.lower() == "index" and (vault / "INDEX.md").is_file():
                continue  # the generated index is a legitimate target
            else:
                found = vl.resolve(link, names)
            if len(found) > 1:
                add("error", "ambiguous-link", note.rel, link.line,
                    f"[[{label}]] matches {', '.join(n.rel for n in found)}", label)
            elif not found:
                key = label.lower().rsplit("/", 1)[-1]
                if key in planned or key == "index":
                    add("warning", "planned-link", note.rel, link.line,
                        f"[[{label}]] is planned but not written", label)
                else:
                    add("error", "unknown-link", note.rel, link.line,
                        f"[[{label}]] matches no note and is not in the manifest", label)
            else:
                dest = found[0]
                if note.is_map and dest is not note:
                    mapped.add(dest.rel)
                if link.heading and not link.heading.startswith("^"):
                    wanted = vl.heading_key(link.heading.split("#")[-1])
                    if wanted not in {vl.heading_key(t) for _, _, t in vl.headings(dest.body)}:
                        add("warning", "missing-heading", note.rel, link.line,
                            f"{dest.rel} has no heading '{link.heading}'", label)

        for target, line in note.md_links():
            if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target) or target.startswith("#"):
                continue
            n_links += 1
            path_part = unquote(target.split("#", 1)[0].split("?", 1)[0])
            if not path_part:
                continue
            dest_path = (vault / path_part.lstrip("/")) if path_part.startswith("/") \
                else note.path.parent / path_part
            if dest_path.exists():
                if note.is_map and dest_path.suffix == ".md":
                    real = dest_path.resolve()
                    mapped.update(n.rel for n in names.get(dest_path.stem.lower(), [])
                                  if n is not note and n.path.resolve() == real)
                continue
            stem = Path(path_part).stem.lower()
            inside = dest_path.resolve().is_relative_to(vault.resolve())
            if inside and path_part.endswith(".md") and stem in planned and stem not in names:
                add("warning", "planned-link", note.rel, line,
                    f"{target} is planned but not written", stem)
            else:
                add("error", "broken-md-link", note.rel, line, f"broken relative link -> {target}")

        exempt = note.is_template or note.is_map or note.type in ("moc", "glossary") \
            or note.rel.startswith("glossary/")
        if not exempt:
            related = next(((i, lvl) for i, lvl, t in heads if lvl == 2 and t == "Related"), None)
            if related is None:
                add("error", "missing-related", note.rel, 0, "no '## Related' section")
            else:
                end = next((i for i, lvl, _ in heads if i > related[0] and lvl <= 2), None)
                last = note.first_line + end if end is not None else float("inf")
                if not any(note.first_line + related[0] < l.line < last for l in links):
                    add("warning", "related-empty", note.rel, note.first_line + related[0],
                        "'## Related' has no wikilink")

    written_maps = {n.key for n in notes if n.is_map}
    for note in notes:
        if note.is_template:
            continue
        plan = planned.get(note.key)
        if planned and plan is None:
            add("warning", "unplanned", note.rel, 0, f"not listed in {vl.MANIFEST_REL}")
        if note.rel in mapped or (note.is_map and note.key == "home"):
            continue
        owner = "home" if note.is_map else (plan.moc.lower() if plan else "")
        if owner and owner in planned and owner not in written_maps:
            add("warning", "map-not-written", note.rel, 0,
                f"not linked from a map yet; its map '{planned[owner].name}' is not written")
        else:
            add("error", "orphan", note.rel, 0, f"not linked from any map under {vl.MAPS_DIR}/")

    findings.sort(key=lambda f: (f["level"] != "error", f["file"], f["line"], f["kind"]))
    return findings, len(notes), n_links


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("paths", nargs="*", type=Path, help="limit the report to these files/folders")
    ap.add_argument("--strict", action="store_true", help="planned links and unwritten maps are errors")
    ap.add_argument("--json", action="store_true", help="machine-readable output")
    ap.add_argument("--vault", type=Path, default=vl.DEFAULT_VAULT, help="vault root")
    args = ap.parse_args(argv)
    vault = args.vault.resolve()
    if not vault.is_dir():
        ap.error(f"vault {vault} is not a directory")
    limits = []
    for p in args.paths:
        full = p.resolve()
        if not full.exists() or not (full == vault or vault in full.parents):
            ap.error(f"{p} does not exist inside the vault {vault}")
        limits.append(full)

    findings, n_files, n_links = check(vault, args.strict)
    if limits:
        def wanted(rel: str) -> bool:
            path = vault / rel
            return any(path == lim or lim in path.parents for lim in limits)

        findings = [f for f in findings if wanted(f["file"])]
        n_files = sum(wanted(n.rel) for n in vl.load_notes(vault, templates=True))
    errors = [f for f in findings if f["level"] == "error"]
    warnings = [f for f in findings if f["level"] == "warning"]

    if args.json:
        print(json.dumps({"files": n_files, "links_in_vault": n_links, "errors": errors,
                          "warnings": warnings}, indent=2, ensure_ascii=False))
    else:
        pending: dict[str, int] = {}
        for f in errors + warnings:
            if f["level"] == "warning" and f["kind"] == "planned-link":
                pending[f["target"]] = pending.get(f["target"], 0) + 1
                continue
            where = f"{f['file']}:{f['line']}" if f["line"] else f["file"]
            print(f"{f['level']}: {where}: [{f['kind']}] {f['message']}")
        if pending:
            print("planned but not yet written (references): "
                  + ", ".join(f"{k} ({v})" for k, v in sorted(pending.items())))
        print(f"validate_links: {n_files} files checked, {len(errors)} errors, "
              f"{len(warnings)} warnings")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
