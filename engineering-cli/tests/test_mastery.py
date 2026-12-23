from datetime import date

import pytest

from conftest import CH1, CH2
from eng.core import assessments, challenges, chapters, labs, mastery, quiz, srs

ANSWERS = {"q01": 1, "q02": [0, 2], "q03": True, "q04": "volatile", "q05": 3.3}


def level(app, chapter=CH1):
    return next(m for m in mastery.chapter_mastery(app) if m.chapter_id == chapter)


def pass_quiz(app):
    q = quiz.load_quiz(app, CH1)
    assert quiz.record_attempt(app, q, q.questions, ANSWERS).passed


def solve(app, ref, hints=0):
    item = challenges.get_workable(app, ref)
    ws = challenges.start(app, item)["workspace"]
    for _ in range(hints):
        challenges.reveal_hint(app, item)
    (ws / "src/add.py").write_text("def add(a, b):\n    return a + b\n")
    assert challenges.run_tests(app, item).passed


def retain(app, clock, cards=("c01", "c02", "c03", "c04")):
    for days in (0, 1, 6):
        clock.advance(days=days)
        for card in cards:
            srs.record_review(app, f"{CH1}-cards", card, 4)


def exam(app, answers=ANSWERS, essay=4):
    attempt = assessments.start_attempt(app, assessments.get_assessment(app, "assess-c-01"))["id"]
    assessments.grade_quiz_part(app, attempt, 0, answers)
    assessments.grade_rubric_part(app, attempt, 1, [{"criterion": "c", "points": essay, "max_points": 4}])
    return assessments.finish_attempt(app, attempt)


def test_pure_rules():
    assert mastery.chapter_level(True, True, True, True) == 4
    assert mastery.chapter_level(False, True, True, True) == 0
    assert mastery.chapter_level(True, False, True, True) == 1
    ok = mastery.applied_ok
    assert not ok(0, 0, 0, 0) and ok(1, 0, 1, 1) and not ok(1, 0, 3, 3) and ok(2, 0, 3, 3)
    assert not ok(0, 2, 1, 3) and ok(1, 1, 1, 3) and ok(0, 2, 0, 2)
    assert mastery.domain_level([]) == 0
    assert mastery.domain_level([4, 4, 4, 4, 0]) == 4 and mastery.domain_level([4, 4, 4, 0]) == 0
    assert mastery.recall_is_current(date(2027, 1, 1), 15, date(2027, 1, 31))
    assert not mastery.recall_is_current(date(2027, 1, 1), 15, date(2027, 2, 1))


def test_reading_and_ticking_is_not_evidence(app):
    chapters.set_status(app, CH1, "read")
    chapters.set_exercise(app, chapters.get_chapter(app, CH1), "1")
    assert level(app).level == 0


def test_full_ladder(app, clock):
    pass_quiz(app)
    assert level(app).level == 1 and "eng review" in level(app).next_step
    retain(app, clock, ("c01", "c02", "c03"))
    assert level(app).level == 1                                # 3 of 5 cards is below 80 %
    clock.advance(days=-7)
    retain(app, clock, ("c04",))
    assert level(app).level == 2
    solve(app, "dbg-001-adder")
    assert level(app).level == 2                                # two linked, one solved
    solve(app, "dbg-002-adder", hints=2)
    assert level(app).level == 3
    assert exam(app)["passed"]
    assert level(app).level == 4 and level(app, CH2).level == 0  # the exam alone lifts nothing
    domain = mastery.domain_mastery(app)[0]
    assert (domain["domain"], domain["level"], domain["mean"], domain["with_evidence"]) == ("c", 0, 2.0, 1)
    clock.advance(days=40)                                       # reviews neglected: recall is stale
    assert level(app).level == 1


def test_second_pass_after_three_weeks_counts_as_retention(app, clock):
    pass_quiz(app)
    clock.advance(days=20)
    pass_quiz(app)
    assert level(app).level == 1
    clock.advance(days=1)
    pass_quiz(app)
    assert level(app).level == 2


@pytest.mark.parametrize("spoil", ["all-hints", "gave-up"])
def test_assisted_solutions_are_not_applied_evidence(app, spoil):
    solve(app, "dbg-001-adder")
    if spoil == "all-hints":
        solve(app, "dbg-002-adder", hints=3)
    else:
        item = challenges.get_workable(app, "dbg-002-adder")
        challenges.start(app, item)
        challenges.give_up(app, item, confirm=True)
        solve(app, "dbg-002-adder")
    applied = level(app).evidence["applied"]
    assert applied["passed"] == ["dbg-001-adder"] and not applied["ok"]


def test_self_scored_essay_cannot_carry_an_exam(app):
    wrong = {**ANSWERS, "q01": 0, "q02": [1]}                   # 60 % automatic, 68 % with a perfect essay
    app.conn.execute("UPDATE assessment_attempts SET passing_score = 65")
    attempt = assessments.start_attempt(app, assessments.get_assessment(app, "assess-c-01"))["id"]
    app.conn.execute("UPDATE assessment_attempts SET passing_score = 65 WHERE id = ?", (attempt,))
    assessments.grade_quiz_part(app, attempt, 0, wrong)
    assessments.grade_rubric_part(app, attempt, 1, [{"criterion": "c", "points": 4, "max_points": 4}])
    assert assessments.finish_attempt(app, attempt)["passed"]
    assert mastery.certifying_assessments(app) == {}
    exam(app)
    assert mastery.certifying_assessments(app) == {"c": ["assess-c-01"]}


def test_bench_lab_is_self_reported(app):
    labs.mark_done(app, labs.get_lab(app, "hw-lab-01-led"), True)
    applied = level(app, CH2).evidence["applied"]
    assert applied["ok"] and applied["self_reported"] == ["hw-lab-01-led"] and level(app, CH2).level == 0


def test_recommendations_and_weakest(app, clock):
    kinds = [a["kind"] for a in mastery.recommendations(app)]
    assert kinds == ["chapter", "challenge"] and mastery.weakest_areas(app) == []
    chapters.set_status(app, CH1, "read")
    actions = mastery.recommendations(app)
    assert [a["kind"] for a in actions] == ["review", "quiz", "challenge"]
    assert "weak area" in actions[2]["reason"]
    srs.record_review(app, f"{CH1}-cards", "c01", 4)
    clock.advance(days=1)
    assert "due" in mastery.recommendations(app)[0]["title"]
    q = quiz.load_quiz(app, CH1)
    quiz.record_attempt(app, q, q.questions, {**ANSWERS, "q01": 0, "q03": False})
    assert mastery.weakest_areas(app)[0]["reason"] == "last quiz score 60 %"
    pass_quiz(app)
    assert mastery.recommendations(app)[1]["ref"] == CH2         # finished: move on
    challenges.start(app, challenges.get_workable(app, "dbg-002-adder"))
    assert mastery.recommendations(app)[2]["ref"] == "dbg-002-adder"
    part = mastery.progress_by_part(app)[0]
    assert (part["planned"], part["written"], part["quiz_passed"]) == (3, 2, 1)
