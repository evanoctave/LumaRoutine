#!/usr/bin/env python3
"""Offline mock-interview runner. Needs Python 3.10+ and PyYAML; does not need the eng CLI.

    python3 mock_interview.py list
    python3 mock_interview.py run 9 --mode friend
    python3 mock_interview.py run                 # least recently practised pack, solo
    python3 mock_interview.py gaps

Scores are self-judgements, stored only in a local JSON file.
"""
from __future__ import annotations

import argparse
import json
import os
import random
import sys
import tempfile
import threading
import time
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Callable

try:
    import yaml
except ImportError:  # pragma: no cover - depends on the host
    sys.exit("mock_interview: PyYAML is required (python3 -c 'import yaml' must succeed).")

PACK_DIR = Path(__file__).resolve().parent / "packs"
DEFAULT_SCORES = Path("~/.engineering-os/mock-scores.json")
QUESTION_SCALE = "0 missed, 1 partial, 2 solid, 3 strong; Enter = not asked"
GAP_THRESHOLD = 2.0

Ask = Callable[[str], str]
Say = Callable[[str], None]


class Quit(Exception):
    """The user typed q or closed the input."""


class MockError(Exception):
    """A problem worth reporting without a traceback."""


# ---------------------------------------------------------------- packs
def load_packs(pack_dir: Path = PACK_DIR) -> list[dict[str, Any]]:
    packs = []
    for path in sorted(pack_dir.glob("*.yaml")):
        try:
            pack = yaml.safe_load(path.read_text(encoding="utf-8"))
        except yaml.YAMLError as exc:
            raise MockError(f"{path}: {exc}") from exc
        problems = check_pack(pack)
        if problems:
            raise MockError(f"{path.name}: " + "; ".join(problems))
        packs.append(pack)
    if not packs:
        raise MockError(f"no packs found in {pack_dir}")
    return packs


def check_pack(pack: Any) -> list[str]:
    """Return a list of structural problems (empty when the pack is usable)."""
    if not isinstance(pack, dict):
        return ["pack is not a mapping"]
    required = ("pack_id", "title", "format", "difficulty", "duration_minutes", "summary",
                "candidate_brief", "setup", "sections", "criteria", "debrief")
    missing = [k for k in required if k not in pack]
    if missing:
        return ["missing " + ", ".join(missing)]
    problems = []
    minutes = sum(s["minutes"] for s in pack["sections"])
    if minutes != pack["duration_minutes"]:
        problems.append(f"section minutes sum to {minutes}, not {pack['duration_minutes']}")
    weight = sum(c["weight"] for c in pack["criteria"])
    if weight != 100:
        problems.append(f"criteria weights sum to {weight}, not 100")
    ids = [q["id"] for s in pack["sections"] for q in s["questions"]]
    if len(ids) != len(set(ids)):
        problems.append("duplicate question ids")
    for section in pack["sections"]:
        for q in section["questions"]:
            if not all(k in q for k in ("category", "prompt", "strong", "probes")):
                problems.append(f"{q.get('id')}: needs category, prompt, strong, probes")
    return problems


def find_pack(packs: list[dict[str, Any]], key: str) -> dict[str, Any]:
    """Accept a full id, a unique prefix, or just the pack number."""
    if key.isdigit():
        key = f"mock-{int(key):02d}-"
    exact = [p for p in packs if p["pack_id"] == key]
    matches = exact or [p for p in packs if p["pack_id"].startswith(key)]
    if len(matches) != 1:
        raise MockError(f"'{key}' matches {len(matches)} packs; see the list command")
    return matches[0]


def next_pack(packs: list[dict[str, Any]], sessions: list[dict[str, Any]]) -> dict[str, Any]:
    """Never-practised packs first, then the one practised longest ago."""
    last = {s["pack_id"]: s["started_at"] for s in sessions}
    return min(packs, key=lambda p: (last.get(p["pack_id"], ""), p["pack_id"]))


# ---------------------------------------------------------------- scores file
def load_scores(path: Path) -> dict[str, Any]:
    if not path.exists():
        return {"version": 1, "sessions": []}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(data["sessions"], list):
            raise TypeError("sessions is not a list")
    except (ValueError, KeyError, TypeError) as exc:
        raise MockError(f"{path} is not a valid scores file ({exc}); it was left untouched. "
                        "Move it aside or pass --scores.") from exc
    return data


def save_session(path: Path, session: dict[str, Any]) -> None:
    """Append one session, replacing the file atomically."""
    data = load_scores(path)
    data["sessions"].append(session)
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=path.parent, suffix=".tmp")
    with os.fdopen(fd, "w", encoding="utf-8") as handle:
        json.dump(data, handle, indent=2)
        handle.write("\n")
    os.replace(tmp, path)


def weighted_percent(criteria: list[dict[str, Any]], scores: dict[str, int]) -> float | None:
    """Weighted mean of score/5 over the criteria that were scored."""
    weight = sum(c["weight"] for c in criteria if c["id"] in scores)
    if not weight:
        return None
    total = sum(c["weight"] * scores[c["id"]] / 5 for c in criteria if c["id"] in scores)
    return round(100 * total / weight, 1)


def category_report(sessions: list[dict[str, Any]]) -> list[tuple[str, float, int, list[str]]]:
    """(category, mean score, questions, weak question keys), weakest first.

    Only the latest score of each question counts, so improvement shows.
    """
    latest: dict[str, tuple[str, int]] = {}
    for session in sessions:
        for q in session.get("questions", []):
            if q.get("score") is not None:
                latest[f"{session['pack_id']}:{q['id']}"] = (q["category"], q["score"])
    by_category: dict[str, list[tuple[str, int]]] = {}
    for key, (category, score) in latest.items():
        by_category.setdefault(category, []).append((key, score))
    rows = [(cat, sum(s for _, s in items) / len(items), len(items),
             sorted(k for k, s in items if s <= 1))
            for cat, items in by_category.items()]
    return sorted(rows, key=lambda r: (r[1], r[0]))


# ---------------------------------------------------------------- session
def _read(ask: Ask, prompt: str) -> str:
    try:
        answer = ask(prompt).strip()
    except EOFError as exc:
        raise Quit from exc
    if answer.lower() == "q":
        raise Quit
    return answer


def _score(ask: Ask, say: Say, prompt: str, low: int, high: int) -> int | None:
    while True:
        answer = _read(ask, prompt)
        if not answer:
            return None
        if answer.isdigit() and low <= int(answer) <= high:
            return int(answer)
        say(f"Enter a number from {low} to {high}, nothing to skip, or q to quit.")


def _bullets(say: Say, heading: str, items: list[str]) -> None:
    if items:
        say(f"  {heading}:")
        for item in items:
            say(f"    - {item}")


def run_session(pack: dict[str, Any], mode: str, ask: Ask, say: Say,
                clock: Callable[[], float] = time.monotonic,
                alarms: bool = False) -> dict[str, Any]:
    """Run one interview and return the record to store (status complete or incomplete)."""
    session: dict[str, Any] = {
        "pack_id": pack["pack_id"], "mode": mode, "status": "incomplete",
        "started_at": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "sections": [], "questions": [], "criteria": {}, "percent": None, "debrief": []}
    start = clock()
    timer: threading.Timer | None = None

    def ask_question_score(q: dict[str, Any]) -> None:
        score = _score(ask, say, f"  score ({QUESTION_SCALE}): ", 0, 3)
        session["questions"].append(
            {"id": q["id"], "category": q["category"], "ref": q.get("ref"), "score": score})

    try:
        say(f"\n== {pack['title']} ({pack['duration_minutes']} min, {mode}) ==")
        say(pack["candidate_brief"].rstrip())
        if mode == "friend":
            say("\nInterviewer only:\n" + pack["setup"].rstrip())
        _read(ask, "\nPress Enter to start the clock (q quits at any prompt). ")
        start = clock()
        for section in pack["sections"]:
            began = clock()
            say(f"\n--- {section['title']}: {section['minutes']} min "
                f"(total elapsed {(began - start) / 60:.1f} min) ---")
            say(section["script"])
            if alarms:
                timer = threading.Timer(
                    section["minutes"] * 60, say,
                    [f"\a\n[time] '{section['title']}' has used its {section['minutes']} minutes."])
                timer.daemon = True
                timer.start()
            for q in section["questions"]:
                say(f"\n[{q['id']}] {q['prompt'].rstrip()}")
                if mode == "friend":
                    _bullets(say, "strong answer", q["strong"])
                    _bullets(say, "probes", q["probes"])
                    ask_question_score(q)
                else:
                    _read(ask, "  answer aloud, then press Enter. ")
                    if q["probes"]:
                        _bullets(say, "follow-ups", q["probes"])
                        _read(ask, "  answer those, then press Enter. ")
            if timer:
                timer.cancel()
            used = clock() - began
            session["sections"].append({"id": section["id"], "seconds": round(used)})
            if used > section["minutes"] * 60:
                say(f"(over budget by {(used - section['minutes'] * 60) / 60:.1f} min)")
        session["duration_seconds"] = round(clock() - start)

        if mode == "solo":
            say("\n== Review: compare your recording with each strong answer ==")
            for section in pack["sections"]:
                for q in section["questions"]:
                    say(f"\n[{q['id']}] {q['prompt'].rstrip()}")
                    _bullets(say, "strong answer", q["strong"])
                    if q.get("ref"):
                        say(f"  full model answer: bank id {q['ref']}")
                    ask_question_score(q)

        say("\n== Scoring sheet (1 to 5; Enter skips) ==")
        for c in pack["criteria"]:
            say(f"\n{c['name']} (weight {c['weight']})\n  5: {c['strong']}\n  1: {c['weak']}")
            score = _score(ask, say, "  score: ", 1, 5)
            if score is not None:
                session["criteria"][c["id"]] = score
        session["percent"] = weighted_percent(pack["criteria"], session["criteria"])

        say("\n== Debrief (one line each) ==")
        for question in pack["debrief"] + ["The one thing to practise before the next mock?"]:
            session["debrief"].append({"q": question, "a": _read(ask, f"{question}\n> ")})
        session["status"] = "complete"
    except (Quit, KeyboardInterrupt):
        say("\nStopped early.")
        session.setdefault("duration_seconds", round(clock() - start))
    finally:
        if timer:
            timer.cancel()
    return session


# ---------------------------------------------------------------- markdown rendering
def render_markdown(pack: dict[str, Any]) -> str:
    slug = pack["format"].replace(" ", "-")
    out = [
        "---",
        f"id: ip-{pack['pack_id']}",
        f"title: \"{pack['title']}\"",
        "type: guide",
        "domain: career",
        f"tags: [interview, mock-interview, {slug}]",
        f"difficulty: {pack['difficulty']}",
        "status: draft",
        "prerequisites: []",
        "next: []",
        "verified: \"rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer\"",
        "updated: 2026-12-23",
        "---", "",
        f"# {pack['title']}", "",
        "> Interviewer copy: contains what strong answers show. Candidates practising alone "
        "should use `mock_interview.py run` instead of reading this page.", "",
        f"{pack['summary']}", "",
        f"Format: {pack['format']}. Length: {pack['duration_minutes']} minutes. "
        f"Source of truth: [{pack['pack_id']}.yaml]({pack['pack_id']}.yaml) "
        "(edit that, then run `render`).", ""]
    if pack.get("chapters"):
        out += ["Prepare with chapters: " + ", ".join(f"`{c}`" for c in pack["chapters"]) + ".", ""]
    if pack.get("materials"):
        out += [f"Materials: [{pack['materials']}]({pack['materials']}).", ""]
    out += ["## Candidate brief", "", pack["candidate_brief"].rstrip(), "",
            "## Interviewer setup", "", pack["setup"].rstrip(), "",
            "## Script"]
    elapsed = 0
    for section in pack["sections"]:
        end = elapsed + section["minutes"]
        out += ["", f"### {section['title']} (minute {elapsed} to {end})", "",
                f"Say: \"{section['script']}\""]
        elapsed = end
        for q in section["questions"]:
            ref = f", bank id `{q['ref']}`" if q.get("ref") else ""
            out += ["", f"**{q['id']}** (`{q['category']}`{ref})", "", q["prompt"].rstrip(), "",
                    "Strong answer shows:", ""]
            out += [f"- {item}" for item in q["strong"]]
            if q["probes"]:
                out += ["", "Probes:", ""] + [f"- {item}" for item in q["probes"]]
    out += ["", "## Scoring sheet", "",
            "Score 1 to 5. Result = sum of (weight x score / 5).", "",
            "| Criterion | Weight | 5 looks like | 1 looks like | Score |",
            "|---|---|---|---|---|"]
    out += [f"| {c['name']} | {c['weight']} | {c['strong']} | {c['weak']} | |"
            for c in pack["criteria"]]
    out += ["", "## Debrief template", "",
            "- Date, mode (friend or recorded), interviewer:",
            "- Weighted result:",
            "- Best moment:",
            "- Weakest answer, and the correct answer in your own words:"]
    out += [f"- {q}" for q in pack["debrief"]]
    out += ["- Chapter or lab to revisit, with a date:", ""]
    return "\n".join(out)


# ---------------------------------------------------------------- CLI
def main(argv: list[str] | None = None, ask: Ask = input, say: Say = print) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--packs", type=Path, default=PACK_DIR, help="pack directory")
    ap.add_argument("--scores", type=Path,
                    default=Path(os.environ.get("MOCK_SCORES") or DEFAULT_SCORES),
                    help="scores file (default: $MOCK_SCORES or ~/.engineering-os/mock-scores.json)")
    sub = ap.add_subparsers(dest="command", required=True)
    sub.add_parser("list", help="list packs")
    sub.add_parser("show", help="print one interviewer script").add_argument("pack")
    render = sub.add_parser("render", help="write packs/<id>.md from the YAML")
    render.add_argument("--check", action="store_true", help="only report stale files")
    run = sub.add_parser("run", help="run a mock interview")
    run.add_argument("pack", nargs="?", help="id, prefix or number; default: least recently practised")
    run.add_argument("--random", action="store_true", help="pick a random pack")
    run.add_argument("--mode", choices=("solo", "friend"), default="solo")
    sub.add_parser("history", help="past sessions")
    sub.add_parser("gaps", help="weakest categories and questions")
    args = ap.parse_args(argv)
    scores_path = args.scores.expanduser()

    try:
        if args.command in ("history", "gaps"):
            sessions = load_scores(scores_path)["sessions"]
            if not sessions:
                say("No sessions recorded yet.")
            elif args.command == "history":
                for s in sessions:
                    result = "n/a" if s.get("percent") is None else f"{s['percent']}%"
                    say(f"{s['started_at']}  {s['pack_id']}  {s['mode']}  {s['status']}  {result}")
            else:
                for category, mean, count, weak in category_report(sessions):
                    flag = "  <- gap" if mean < GAP_THRESHOLD else ""
                    say(f"{category:16} {mean:.2f}/3 over {count} question(s){flag}")
                    for key in weak:
                        say(f"    redo {key}")
            return 0

        packs = load_packs(args.packs)
        if args.command == "list":
            for p in packs:
                say(f"{p['pack_id']:42} {p['duration_minutes']:3} min  {p['title']}")
        elif args.command == "show":
            say(render_markdown(find_pack(packs, args.pack)))
        elif args.command == "render":
            stale = []
            for p in packs:
                target = args.packs / f"{p['pack_id']}.md"
                text = render_markdown(p)
                if not target.exists() or target.read_text(encoding="utf-8") != text:
                    stale.append(target.name)
                    if not args.check:
                        target.write_text(text, encoding="utf-8")
            say(f"{'stale' if args.check else 'written'}: {len(stale)}")
            return 1 if args.check and stale else 0
        else:
            sessions = load_scores(scores_path)["sessions"]  # fail before, not after, the interview
            if args.pack:
                pack = find_pack(packs, args.pack)
            elif args.random:
                pack = random.choice(packs)
            else:
                pack = next_pack(packs, sessions)
            session = run_session(pack, args.mode, ask, say, alarms=sys.stdout.isatty())
            if session["questions"] or session["criteria"] or session["sections"]:
                save_session(scores_path, session)
                say(f"\nSaved to {scores_path} (status {session['status']}, "
                    f"result {session['percent'] if session['percent'] is not None else 'n/a'}).")
            else:
                say("Nothing to save.")
    except MockError as exc:
        print(f"mock_interview: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
