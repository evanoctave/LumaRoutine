import pytest

from conftest import CH1
from eng.core import grading, quiz
from eng.core.errors import NotFoundError

MCQ = {"id": "q", "type": "mcq", "prompt": "p", "choices": ["x", "y", "z"], "answer": 1}
MULTI = {**MCQ, "type": "multi", "answer": [0, 2]}
TF = {"id": "q", "type": "truefalse", "prompt": "p", "answer": False}
SHORT = {"id": "q", "type": "short", "prompt": "p", "answer": ["Stack Overflow", "overflow"]}
NUM = {"id": "q", "type": "numeric", "prompt": "p", "answer": 3.3, "tolerance": 0.05}


@pytest.mark.parametrize("question, given, expected", [
    (MCQ, 1, True), (MCQ, 0, False), (MCQ, True, False), (MCQ, "1", False), (MCQ, None, False),
    (MULTI, [2, 0], True), (MULTI, [0, 2, 2], True), (MULTI, [0], False), (MULTI, [0, 1, 2], False), (MULTI, 0, False),
    (TF, False, True), (TF, True, False), (TF, 0, False), (TF, None, False),
    (SHORT, "  stack   OVERFLOW ", True), (SHORT, "overflow", True), (SHORT, "stackoverflow", False), (SHORT, "", False),
    (NUM, 3.35, True), (NUM, 3.25, True), (NUM, 3.351, False), (NUM, float("nan"), False), (NUM, "3.3", False),
    ({**NUM, "tolerance": None, "answer": 0.3}, 0.1 + 0.2, True), ({**NUM, "tolerance": 0, "answer": 4}, 4.001, False),
])
def test_grade(question, given, expected):
    assert grading.grade_answer(question, given) is expected


@pytest.mark.parametrize("question, raw, parsed", [
    (MCQ, "B)", 1), (MCQ, "2", 1), (MULTI, "a, c", [0, 2]), (MULTI, "ca", [0, 2]), (TF, "No", False),
    (NUM, "0x10", 16.0), (NUM, "1e-3", 0.001), (SHORT, " a b ", "a b")])
def test_parse(question, raw, parsed):
    assert grading.parse_answer(question, raw) == parsed


@pytest.mark.parametrize("question, raw", [(MCQ, "d"), (MCQ, "0"), (MCQ, ""), (MULTI, "a q"), (TF, "maybe"),
                                           (NUM, "3 V"), (NUM, "inf"), (SHORT, "  ")])
def test_parse_rejects(question, raw):
    with pytest.raises(grading.AnswerFormatError):
        grading.parse_answer(question, raw)


@pytest.mark.parametrize("bad", [
    None, {}, {**MCQ, "answer": 3}, {**MCQ, "answer": True}, {**MCQ, "choices": ["x"]}, {**MULTI, "answer": []},
    {**TF, "answer": "yes"}, {**SHORT, "answer": [""]}, {**NUM, "answer": "3"}, {**NUM, "tolerance": -1},
    {**MCQ, "type": "essay"}])
def test_question_problem(bad):
    assert grading.question_problem(bad)


def test_seeded_order_is_reproducible():
    items = list(range(20))
    assert quiz.seeded_shuffle(items, 7) == quiz.seeded_shuffle(items, 7) != items
    assert sorted(quiz.seeded_shuffle(items, 7)) == items


ALL_RIGHT = {"q01": 1, "q02": [0, 2], "q03": True, "q04": "VOLATILE", "q05": 3.31}


def test_attempts_and_wrong_questions(app):
    q = quiz.load_quiz(app, "1.01")
    assert q.id == f"{CH1}-quiz"
    first = quiz.record_attempt(app, q, q.questions, {**ALL_RIGHT, "q01": 0, "q02": None})
    assert (first.correct, first.answered, first.complete, first.passed) == (3, 4, False, False)
    assert quiz.wrong_question_ids(app, q.id) == ["q01", "q02"]
    retry = quiz.record_attempt(app, q, quiz.select_questions(q, only_ids=["q01"]), {"q01": 1}, "retry-wrong")
    assert retry.score_pct == 100 and not retry.passed          # a retry is never a pass of the quiz
    assert quiz.wrong_question_ids(app, q.id) == ["q02"]
    assert quiz.record_attempt(app, q, q.questions[:2], ALL_RIGHT).mode == "subset"
    assert quiz.record_attempt(app, q, q.questions, ALL_RIGHT).passed
    rows = quiz.attempts(app, q.id)
    assert [r["passed"] for r in rows] == [True, False, False, False]
    assert quiz.attempt_answers(app, first.attempt_id)[0] == {"position": 0, "question_id": "q01", "given": 0, "correct": False}


def test_public_question_hides_the_answer():
    assert not {"answer", "explanation", "tolerance"} & set(quiz.public_question({**NUM, "explanation": "e"}))


def test_chapter_without_quiz(app):
    with pytest.raises(NotFoundError, match="no quiz"):
        quiz.load_quiz(app, "1.02")
