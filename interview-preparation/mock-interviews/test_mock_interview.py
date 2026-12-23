"""Tests for mock_interview.py and the packs. Run: python3 -m pytest (from this directory)."""
from __future__ import annotations

import itertools
import json
from pathlib import Path

import pytest
import yaml

import mock_interview as mi

ROOT = Path(__file__).resolve().parents[2]
CATEGORIES = {"c-language", "cpp", "embedded", "rtos", "architecture", "os", "linux", "networking",
              "electronics", "digital-logic", "debugging", "firmware-design", "system-design",
              "hardware-design", "behavioral", "dsa"}
PACKS = mi.load_packs()


def bank_ids() -> set[str]:
    files = list(ROOT.glob("textbooks/*/*/interview.yaml"))
    files += ROOT.glob("interview-preparation/question-bank/**/*.yaml")
    return {q["id"] for f in files for q in yaml.safe_load(f.read_text(encoding="utf-8"))["questions"]}


def scripted(answers):
    feed = iter(answers)

    def ask(_prompt: str) -> str:
        try:
            return next(feed)
        except StopIteration:
            raise EOFError from None
    return ask


def quiet(_text: str) -> None:
    pass


def test_at_least_twelve_packs_with_unique_ids():
    assert len(PACKS) >= 12
    assert len({p["pack_id"] for p in PACKS}) == len(PACKS)


@pytest.mark.parametrize("pack", PACKS, ids=lambda p: p["pack_id"])
def test_pack_content(pack):
    assert mi.check_pack(pack) == []
    assert (mi.PACK_DIR / f"{pack['pack_id']}.yaml").exists()
    known = bank_ids()
    for section in pack["sections"]:
        for q in section["questions"]:
            assert q["category"] in CATEGORIES
            assert q["strong"]
            assert q.get("ref") is None or q["ref"] in known, q["ref"]


@pytest.mark.parametrize("pack", PACKS, ids=lambda p: p["pack_id"])
def test_rendered_markdown_is_current(pack):
    target = mi.PACK_DIR / f"{pack['pack_id']}.md"
    assert target.read_text(encoding="utf-8") == mi.render_markdown(pack)


@pytest.mark.parametrize("mode", ["solo", "friend"])
@pytest.mark.parametrize("pack", PACKS, ids=lambda p: p["pack_id"])
def test_every_pack_runs_to_completion(pack, mode):
    # "3" is accepted as a question score, a criterion score, a keypress and a debrief line.
    session = mi.run_session(pack, mode, lambda _p: "3", quiet, clock=itertools.count().__next__)
    questions = sum(len(s["questions"]) for s in pack["sections"])
    assert session["status"] == "complete"
    assert len(session["questions"]) == questions
    assert session["percent"] == 60.0


def test_solo_mode_hides_answers_until_after_the_interview():
    pack = PACKS[0]
    shown: list[str] = []
    mi.run_session(pack, "solo", lambda _p: "", shown.append)
    review = next(i for i, line in enumerate(shown) if "== Review" in line)
    assert not any("strong answer:" in line for line in shown[:review])
    assert any("strong answer:" in line for line in shown[review:])


def test_bad_score_is_asked_again():
    said: list[str] = []
    assert mi._score(scripted(["9", "x", "2"]), said.append, "?", 0, 3) == 2
    assert len(said) == 2


def test_quit_keeps_partial_record():
    session = mi.run_session(PACKS[0], "friend", scripted(["", "2", "q"]), quiet)
    assert session["status"] == "incomplete"
    assert [q["score"] for q in session["questions"]] == [2]


def test_weighted_percent_uses_only_scored_criteria():
    criteria = [{"id": "a", "weight": 75}, {"id": "b", "weight": 25}]
    assert mi.weighted_percent(criteria, {"a": 5, "b": 1}) == 80.0
    assert mi.weighted_percent(criteria, {"b": 5}) == 100.0
    assert mi.weighted_percent(criteria, {}) is None


def test_category_report_uses_latest_score_and_sorts_weakest_first():
    def session(score_a, score_b):
        return {"pack_id": "p", "questions": [
            {"id": "q1", "category": "rtos", "score": score_a},
            {"id": "q2", "category": "cpp", "score": score_b},
            {"id": "q3", "category": "cpp", "score": None}]}
    rows = mi.category_report([session(0, 3), session(3, 1)])
    assert rows == [("cpp", 1.0, 1, ["p:q2"]), ("rtos", 3.0, 1, [])]


def test_find_and_next_pack():
    assert mi.find_pack(PACKS, "9")["pack_id"] == "mock-09-debugging-session"
    assert mi.find_pack(PACKS, "mock-12")["pack_id"] == "mock-12-behavioural"
    with pytest.raises(mi.MockError):
        mi.find_pack(PACKS, "mock-")
    done = [{"pack_id": PACKS[0]["pack_id"], "started_at": "2027-01-01"}]
    assert mi.next_pack(PACKS, done) is PACKS[1]


def test_cli_run_saves_then_reports(tmp_path):
    scores = tmp_path / "sub" / "scores.json"
    args = ["--scores", str(scores)]
    for _ in range(2):
        assert mi.main(args + ["run", "8"], ask=lambda _p: "1", say=quiet) == 0
    data = json.loads(scores.read_text())
    assert [s["status"] for s in data["sessions"]] == ["complete", "complete"]
    out: list[str] = []
    assert mi.main(args + ["gaps"], say=out.append) == 0
    assert any("electronics" in line and "gap" in line for line in out)
    assert mi.main(args + ["history"], say=out.append) == 0
    assert list(scores.parent.glob("*.tmp")) == []


def test_quitting_before_the_start_saves_nothing(tmp_path):
    scores = tmp_path / "s.json"
    assert mi.main(["--scores", str(scores), "run", "1"], ask=scripted(["q"]), say=quiet) == 0
    assert not scores.exists()


@pytest.mark.parametrize("content", ["not json", "[]", '{"sessions": 5}'])
def test_corrupt_scores_file_is_left_alone(tmp_path, content):
    scores = tmp_path / "s.json"
    scores.write_text(content)
    assert mi.main(["--scores", str(scores), "run", "1"], ask=lambda _p: "1", say=quiet) == 2
    assert scores.read_text() == content
