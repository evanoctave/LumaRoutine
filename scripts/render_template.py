#!/usr/bin/env python3
"""Dependency-light project generator for the templates in project-templates/.

`eng new` (engineering-cli) is the full front end. This script does the same core job with
only the standard library and PyYAML, so templates stay usable and verifiable without the CLI.

    python3 scripts/render_template.py --list
    python3 scripts/render_template.py c-project my-tool --dir ~/code/my-tool
    python3 scripts/render_template.py c-project my-tool --var description="A tool" --var author="E. B."
    python3 scripts/render_template.py --verify c-project      # generate in a temp dir, run its verify commands

Substitution contract (docs/CONVENTIONS.md section 13): the exact text `{{name}}` (no spaces) is
replaced, in file names and in text file contents, for the built-in variables project_name,
project_slug, author, year, description and for every variable declared in
template.yaml. Any other double-brace text (for example `${{ matrix.os }}` or `{{ value }}`) is
left untouched. Binary files are copied unchanged.
"""
from __future__ import annotations

import argparse
import datetime
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

import yaml

ROOT = pathlib.Path(__file__).resolve().parent.parent
TEMPLATES = ROOT / "project-templates"


def slugify(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-") or "project"


def load(template: str) -> tuple[pathlib.Path, dict]:
    tdir = TEMPLATES / template
    manifest = tdir / "template.yaml"
    if not manifest.is_file():
        sys.exit(f"render_template: no such template: {template} (try --list)")
    return tdir, yaml.safe_load(manifest.read_text(encoding="utf-8")) or {}


def variables(meta: dict, name: str, overrides: dict[str, str]) -> dict[str, str]:
    values = {
        "project_name": name,
        "project_slug": slugify(name),
        "author": "Your Name",
        "year": str(datetime.date.today().year),
        "description": "",
    }
    for var in meta.get("variables") or []:
        key = var["name"]
        if key in ("project_name", "project_slug"):
            continue
        if var.get("default") not in (None, ""):
            values[key] = str(var["default"])
        else:
            values.setdefault(key, "")
    values.update(overrides)
    return values


def substitute(text: str, values: dict[str, str]) -> str:
    for key, val in values.items():
        text = text.replace("{{" + key + "}}", val)
    return text


def render(template: str, name: str, dest: pathlib.Path, overrides: dict[str, str]) -> dict:
    tdir, meta = load(template)
    skeleton = tdir / "skeleton"
    if not skeleton.is_dir():
        sys.exit(f"render_template: {template} has no skeleton/ directory")
    if dest.exists() and any(dest.iterdir()):
        sys.exit(f"render_template: refusing to write into non-empty directory {dest}")
    values = variables(meta, name, overrides)
    for src in sorted(skeleton.rglob("*")):
        rel = pathlib.Path(substitute(str(src.relative_to(skeleton)), values))
        out = dest / rel
        if src.is_dir():
            out.mkdir(parents=True, exist_ok=True)
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        try:
            out.write_text(substitute(src.read_text(encoding="utf-8"), values), encoding="utf-8")
        except UnicodeDecodeError:
            shutil.copyfile(src, out)
        shutil.copymode(src, out)
    return meta


def verify(template: str) -> int:
    with tempfile.TemporaryDirectory(prefix=f"eos-template-{template}-") as tmp:
        dest = pathlib.Path(tmp) / "demo-project"
        meta = render(template, "demo-project", dest, {})
        checks = meta.get("verify") or {}
        if not checks:
            print(f"SKIP  {template}: no verify commands declared")
            return 0
        for step in ("build", "test"):
            cmd = checks.get(step)
            if not cmd:
                continue
            proc = subprocess.run(cmd, shell=True, cwd=dest, capture_output=True, text=True)
            if proc.returncode != 0:
                print(f"FAIL  {template}: {step}: {cmd}\n{(proc.stdout + proc.stderr)[-3000:]}")
                return 1
        print(f"PASS  {template}: generated project builds and its tests pass")
        return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("template", nargs="?")
    ap.add_argument("name", nargs="?")
    ap.add_argument("--dir", type=pathlib.Path, help="target directory (default: ./<project_slug>)")
    ap.add_argument("--var", action="append", default=[], metavar="KEY=VALUE")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--verify", action="store_true", help="generate into a temp dir and run the verify commands")
    args = ap.parse_args()

    if args.list:
        for manifest in sorted(TEMPLATES.glob("*/template.yaml")):
            meta = yaml.safe_load(manifest.read_text(encoding="utf-8")) or {}
            print(f"{manifest.parent.name:24s} {meta.get('title', '')}")
        return 0
    if not args.template:
        ap.error("template name required (or --list)")
    if args.verify:
        return verify(args.template)
    if not args.name:
        ap.error("project name required")
    overrides = dict(v.split("=", 1) for v in args.var)
    dest = args.dir or pathlib.Path.cwd() / slugify(args.name)
    meta = render(args.template, args.name, dest, overrides)
    print(f"created {dest}")
    for cmd in meta.get("post_create") or []:
        print(f"  next: {cmd}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
