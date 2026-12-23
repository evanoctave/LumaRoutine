"""Fixtures: a small content tree that follows docs/CONVENTIONS.md, a controllable clock, and a
CLI runner with scripted stdin. Nothing here reads the real repository content."""
from __future__ import annotations

import io
import json
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path
from types import SimpleNamespace

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from eng.cli import main  # noqa: E402
from eng.core.app import open_app  # noqa: E402

CH1, CH2 = "tb-1-01-basics", "tb-1-02-pointers"

QUIZ = """\
quiz_id: {ch}-quiz
source: {ch}
title: "Basics check"
questions:
  - {{id: q01, type: mcq, prompt: "Pick b", choices: ["x", "y", "z"], answer: 1, explanation: "Because y."}}
  - {{id: q02, type: multi, prompt: "Pick a and c", choices: ["x", "y", "z"], answer: [0, 2], explanation: "Both."}}
  - {{id: q03, type: truefalse, prompt: "Is a zebrafish an animal?", answer: true, explanation: "Yes."}}
  - {{id: q04, type: short, prompt: "Keyword?", answer: ["volatile", "the volatile keyword"], explanation: "Q."}}
  - {{id: q05, type: numeric, prompt: "Volts?", answer: 3.3, tolerance: 0.05, explanation: "Rail."}}
"""
RIGHT = "b\na c\nt\nvolatile\n3.3\n"


def write(root: Path, rel: str, text: str) -> Path:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    return path


def chapter(ident: str, title: str, prereq: str = "", body: str = "") -> str:
    return (f"---\nid: {ident}\ntitle: {title}\ntype: chapter\ndomain: c\ntags: [t]\ndifficulty: 1\nstatus: draft\n"
            f"prerequisites: [{prereq}]\nnext: []\nupdated: 2026-12-22\n---\n# {title}\n\n## 1. Body\n\n{body}\n")


def challenge(ident: str, skill: str, difficulty: int = 1, hints: int = 3) -> dict[str, str]:
    checker = ("import pathlib, sys\nsys.path.insert(0, 'src')\nfrom add import add\n"
               "if add(2, 3) != 5:\n    print('FAIL add'); sys.exit(1)\nprint('ok')\n")
    return {
        "README.md": f"---\nid: {ident}\ntitle: T\ntype: challenge\n---\n# Adder\n\nSums come out wrong.\n",
        "challenge.yaml": f"""\
id: {ident}
title: "The adder that subtracts"
kind: debugging
category: integer-overflow
difficulty: {difficulty}
language: python
summary: "Sums come out wrong."
commands: {{test: "'{sys.executable}' tests/check.py"}}
files: {{editable: [src/add.py], readonly: [tests/check.py]}}
hints: hints.md
solution_dir: solution
verify: {{timeout_seconds: 20}}
platforms: [linux, macos]
skills: [{skill}]
""",
        "src/add.py": "def add(a, b):\n    return a - b\n",
        "tests/check.py": checker,
        "hints.md": "# Hints\n\n" + "\n".join(f"## Hint {n}\n\nsecret hint {n}\n" for n in range(1, hints + 1)),
        "solution/SOLUTION.md": "# Root cause\n\nxyzzy-spoiler: minus instead of plus.\n",
        "solution/src/add.py": "def add(a, b):\n    return a + b\n",
    }


@pytest.fixture
def repo(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    monkeypatch.delenv("ENGOS_DISABLE_FTS", raising=False)
    root = tmp_path / "repo"
    write(root, "docs/CONVENTIONS.md", "# Conventions\n")
    write(root, "textbooks/TABLE_OF_CONTENTS.md",
          "---\nid: toc\ntitle: TOC\ntype: doc\n---\n# TOC\n\n## Part 1 — C programming (`01-c`)\n\n| # | id | Title |\n|---|---|---|\n"
          f"| 01 | `{CH1}` | Basics |\n| 02 | `{CH2}` | Pointers |\n| 03 | `tb-1-03-later` | Later |\n")
    base = "textbooks/01-c/01-basics"
    write(root, f"{base}/README.md", chapter(CH1, "Basics", body="The quokka compiles code."))
    write(root, f"{base}/quiz.yaml", QUIZ.format(ch=CH1))
    write(root, f"{base}/flashcards.yaml", f"deck_id: {CH1}-cards\nsource: {CH1}\ntitle: Basics\ncards:\n"
          + "".join(f"  - {{id: c0{n}, front: 'front {n}', back: 'back {n}'}}\n" for n in range(1, 6)))
    write(root, f"{base}/interview.yaml", f"""\
bank_id: iq-{CH1}
category: c-language
source: {CH1}
title: Basics
questions:
  - {{id: iq-{CH1}-01, question: "What is volatile?", level: intern, difficulty: 2, answer: "model-answer", key_points: [p1, p2]}}
""")
    write(root, f"{base}/exercises.md", "# Exercises\n\n## Exercise 1 ★\n\nDo.\n\n## Exercise 2 ★★\n\nDo.\n")
    write(root, f"{base}/solutions/solutions.md", "# Solutions\n\nxyzzy-spoiler\n")
    write(root, "textbooks/01-c/02-pointers/README.md", chapter(CH2, "Pointers", CH1))
    write(root, "knowledge-base/c/volatile-keyword.md",
          "---\nid: kb-volatile-keyword\ntitle: volatile\ntype: note\ndomain: c\n---\n# volatile\n\nSee [[pointer]].\n")
    write(root, "knowledge-base/c/pointer.md",
          f"---\nid: kb-pointer\ntitle: Pointer\ntype: note\ndomain: c\nsources: [{CH2}]\n---\n# Pointer\n\nAddress.\n")
    for name, skill in (("001-adder", CH1), ("002-adder", CH1)):
        for rel, text in challenge(f"dbg-{name}", skill, difficulty=int(name[2])).items():
            write(root, f"debugging-arena/challenges/{name}/{rel}", text)
    write(root, "hardware-labs/01-led/lab.yaml", f"""\
id: hw-lab-01-led
title: LED
track: hardware
platforms: [arduino-uno]
difficulty: 1
prerequisites: [{CH2}]
objectives: [Blink]
solution_dir: solution
validation: {{physically_validated: false}}
safety: ["3.3 V only"]
""")
    write(root, "hardware-labs/01-led/README.md", "# LED lab\n\nWire it.\n")
    write(root, "hardware-labs/01-led/starter/main.c", "int main(void) { return 0; }\n")
    write(root, "hardware-labs/01-led/solution/NOTES.md", "# Notes\n\nResistor.\n")
    write(root, "assessments/beginner/a1/assessment.yaml", """\
id: assess-c-01
title: C exam
level: beginner
domains: [c]
time_limit_minutes: 60
parts:
  - {kind: quiz, file: quiz.yaml, weight: 80}
  - {kind: written, file: written.md, weight: 20, rubric: rubric.md}
passing_score: 70
""")
    write(root, "assessments/beginner/a1/quiz.yaml", QUIZ.format(ch="assess-c-01"))
    write(root, "project-templates/c-project/template.yaml", "name: c-project\ntitle: C project\ndescription: d\n")
    write(root, "reusable-libraries/c/ring/README.md", "# Ring buffer\n\nBuffer.\n")
    return root


class Clock:
    """A clock tests can move. Noon UTC keeps the local date stable in most timezones."""

    def __init__(self) -> None:
        self.now = datetime(2027, 1, 10, 12, 0, tzinfo=timezone.utc)

    def __call__(self) -> datetime:
        return self.now

    def advance(self, **delta: float) -> None:
        self.now += timedelta(**delta)


@pytest.fixture
def clock() -> Clock:
    return Clock()


@pytest.fixture
def home(tmp_path: Path) -> Path:
    return tmp_path / "home"


@pytest.fixture
def app(repo: Path, home: Path, clock: Clock):
    with open_app(root=repo, home=home, environ={}, clock=clock) as opened:
        yield opened


@pytest.fixture
def cli(repo: Path, home: Path, monkeypatch: pytest.MonkeyPatch):
    """``cli("quiz", ID, stdin="b\\n")`` -> namespace(code, out, err, json)."""
    monkeypatch.setenv("ENGOS_NOW", "2027-01-10T12:00:00Z")

    def run(*argv: str, stdin: str = "") -> SimpleNamespace:
        out, err = io.StringIO(), io.StringIO()
        code = main(["--root", str(repo), "--home", str(home), *argv], io.StringIO(stdin), out, err)
        return SimpleNamespace(code=code, out=out.getvalue(), err=err.getvalue(),
                               json=lambda: json.loads(out.getvalue()))

    return run
