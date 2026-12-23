import os
import sys
import time

import pytest

from conftest import write
from eng.core import assessments, backup, challenges, content, interview, labs, quiz
from eng.core.errors import ConfirmationRequired, ContentError, MissingToolsError, StateError


def get(app, ref="dbg-001-adder"):
    return challenges.get_workable(app, ref)


def fix(app, item):
    (challenges.workspace_path(app, item.id) / "src/add.py").write_text(
        (app.abspath(item.dir) / "solution/src/add.py").read_text())


def test_start_hides_solution_and_hints(app):
    item = get(app)
    with pytest.raises(StateError, match="not been started"):
        challenges.run_tests(app, item)
    first = challenges.start(app, item)
    ws = first["workspace"]
    assert first["created"] and (ws / "src/add.py").is_file()
    assert not (ws / "solution").exists() and not (ws / "hints.md").exists()
    (ws / "src/add.py").write_text("mine")
    assert not challenges.start(app, item)["created"] and (ws / "src/add.py").read_text() == "mine"


def test_unusual_solution_paths_are_still_excluded(app, repo):
    path = repo / "debugging-arena/challenges/001-adder/challenge.yaml"
    path.write_text(path.read_text().replace("solution_dir: solution", "solution_dir: ./solution/"))
    assert not (challenges.start(app, get(app))["workspace"] / "solution").exists()


def test_fail_fix_pass_solution(app):
    item = get(app)
    challenges.start(app, item)
    with pytest.raises(StateError, match="locked"):
        challenges.solution(app, item)
    failed = challenges.run_tests(app, item)
    assert (failed.passed, failed.exit_code, failed.status) == (False, 1, "started") and "FAIL add" in failed.output
    fix(app, item)
    passed = challenges.run_tests(app, item)
    assert passed.passed and passed.newly_solved and passed.status == "solved"
    assert not challenges.run_tests(app, item).newly_solved
    assert [r["passed"] for r in challenges.test_history(app, item.id)] == [1, 1, 0]
    sol = challenges.solution(app, item)
    assert "Root cause" in sol["text"] and sol["files"] == ["src/add.py"]
    with pytest.raises(StateError, match="already solved"):
        challenges.give_up(app, item, confirm=True)


def test_editing_the_tests_does_not_count(app):
    item = get(app)
    ws = challenges.start(app, item)["workspace"]
    (ws / "tests/check.py").write_text("print('ok')\n")
    run = challenges.run_tests(app, item)
    assert run.passed and run.tampered == ("tests/check.py",) and run.status == "started"


def test_hints_are_counted(app):
    item = get(app)
    challenges.start(app, item)
    assert challenges.revealed_hints(app, item) == []
    numbers = [challenges.reveal_hint(app, item) for _ in range(4)]
    assert [(h["number"], h["new"]) for h in numbers] == [(1, True), (2, True), (3, True), (3, False)]
    assert "secret hint 1" in numbers[0]["text"] and "secret hint 2" not in numbers[0]["text"]
    assert challenges.work_row(app, item.id)["hints_revealed"] == 3


def test_giving_up_is_permanent(app):
    item = get(app)
    challenges.start(app, item)
    with pytest.raises(ConfirmationRequired):
        challenges.give_up(app, item)
    challenges.give_up(app, item, confirm=True)
    assert challenges.solution(app, item)["text"]
    fix(app, item)
    run = challenges.run_tests(app, item)
    assert run.passed and run.status == "gave_up"
    challenges.reset(app, item, confirm=True)
    assert challenges.status_of(app, item.id) == "gave_up"
    assert challenges.summary(app)["solved"] == 0


def test_reset_keeps_the_old_work(app):
    item = get(app)
    ws = challenges.start(app, item)["workspace"]
    with pytest.raises(ConfirmationRequired):
        challenges.reset(app, item)
    for text in ("one", "two", "three"):                        # same timestamp each time
        (ws / "src/add.py").write_text(text)
        previous = challenges.reset(app, item, confirm=True)["previous"]
        assert (previous / "src/add.py").read_text() == text
    assert "a - b" in (ws / "src/add.py").read_text()


def test_timeout_kills_the_process_group(tmp_path):
    script = f"'{sys.executable}' -c 'import time; time.sleep(60)' & echo $! > pid; wait"
    started = time.monotonic()
    code, output, _seconds, timed_out = challenges.run_command(script, tmp_path, 1)
    assert timed_out and code == challenges.TIMEOUT_EXIT_CODE and "TIMEOUT" in output
    assert time.monotonic() - started < 10
    pid = int((tmp_path / "pid").read_text())
    for _ in range(50):
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            return
        if os.path.exists(f"/proc/{pid}/stat") and open(f"/proc/{pid}/stat").read().split(")")[-1].split()[0] == "Z":
            return      # killed, merely not reaped by this container's init
        time.sleep(0.1)
    pytest.fail("background child survived the timeout")


def test_missing_tools_and_unsafe_id(app, repo):
    path = repo / "debugging-arena/challenges/001-adder/challenge.yaml"
    path.write_text(path.read_text() + "requires: [no-such-tool-xyz]\n")
    item = get(app)
    challenges.start(app, item)
    with pytest.raises(MissingToolsError, match="no-such-tool-xyz"):
        challenges.run_tests(app, item)
    with pytest.raises(ContentError):
        challenges.workspace_path(app, "../escape")


def test_list_filters(app):
    assert len(challenges.list_challenges(app, kind="debugging", difficulty=2)) == 1
    challenges.start(app, get(app))
    assert [c["id"] for c in challenges.list_challenges(app, status="started")] == ["dbg-001-adder"]


def test_bench_lab(app):
    lab = labs.get_lab(app, "hw-lab-01-led")
    challenges.start(app, lab)
    with pytest.raises(ContentError, match="no automated test"):
        challenges.run_tests(app, lab)
    with pytest.raises(StateError):
        challenges.solution(app, lab)
    record = labs.mark_done(app, lab, False, "simulated")
    assert record["tests_passed"] is None and "physical hardware: no" in record["statement"]
    assert "2027-01-10" in record["statement"] and labs.lab_state(app, lab)["status"] == "done"
    assert "Resistor" in challenges.solution(app, lab)["text"] and labs.counts_as_evidence(app, lab)


def test_lab_with_tests_needs_a_recorded_pass(app, repo):
    write(repo, "firmware-labs/01-x/lab.yaml", "id: fw-lab-01-x\ntitle: X\ntrack: firmware\nprerequisites: []\n"
          "commands: {test: 'test -f done.txt'}\nsolution_dir: solution\nverify: {timeout_seconds: 5}\n")
    lab = labs.get_lab(app, "fw-lab-01-x")
    ws = challenges.start(app, lab)["workspace"]
    assert labs.mark_done(app, lab, True)["tests_passed"] == 0 and not labs.counts_as_evidence(app, lab)
    (ws / "done.txt").touch()
    assert challenges.run_tests(app, lab).newly_solved and labs.counts_as_evidence(app, lab)


def test_chapter_lab_workspace_mirrors_the_repository(app, repo):
    base = "textbooks/01-c/01-basics"
    write(repo, f"{base}/lab.md", "---\nid: tb-1-01-basics-lab\ntitle: Lab\ntype: lab\n---\n# Lab\n\nDo it.\n")
    write(repo, f"{base}/lab/Makefile", "test:\n\tgrep -q fixed answer.txt\n\tgrep -q Ring ../../../../reusable-libraries/c/ring/README.md"
          "\n\ttest -f ../examples/e.c && test -f ../../../../firmware-labs/common/kit.mk\n")
    write(repo, f"{base}/lab/answer.txt", "todo\n")
    write(repo, f"{base}/examples/e.c", "int x;\n")
    write(repo, f"{base}/solutions/lab/answer.txt", "fixed\n")
    write(repo, "firmware-labs/common/kit.mk", "")
    lab = labs.get_lab(app, "1.01")
    assert (lab.id, lab.kind, lab.test_command) == ("tb-1-01-basics-lab", "lab", "make test")
    ws = challenges.start(app, lab)["workspace"]
    assert (ws / "LAB.md").is_file()
    assert not any("solution" in str(p) for p in challenges.workspace_path(app, lab.id).rglob("*"))
    assert not challenges.run_tests(app, lab).passed
    (ws / "answer.txt").write_text("fixed\n")
    shared = challenges.workspace_path(app, lab.id) / "reusable-libraries"
    shared.unlink()                                             # e.g. after restoring a backup
    assert challenges.run_tests(app, lab).newly_solved and shared.is_symlink()
    assert challenges.solution(app, lab)["files"] == ["answer.txt"]
    assert backup.create_backup(app)["skipped"] == []


ANSWERS = {"q01": 1, "q02": [0, 2], "q03": True, "q04": "volatile", "q05": 3.3}


def test_assessment(app, clock):
    exam = assessments.get_assessment(app, "assess-c-01")
    attempt = assessments.start_attempt(app, exam)
    with pytest.raises(StateError, match="still in progress"):
        assessments.start_attempt(app, exam)
    clock.advance(minutes=30)
    assert assessments.seconds_remaining(app, attempt) == 1800
    assert assessments.grade_quiz_part(app, attempt["id"], 0, {**ANSWERS, "q01": 0})["score_pct"] == 80
    with pytest.raises(StateError):
        assessments.grade_quiz_part(app, attempt["id"], 1, {})
    with pytest.raises(ValueError):
        assessments.grade_rubric_part(app, attempt["id"], 1, [{"criterion": "c", "points": 6, "max_points": 5}])
    assessments.grade_rubric_part(app, attempt["id"], 1, [{"criterion": "c", "points": 2, "max_points": 4}])
    done = assessments.finish_attempt(app, attempt["id"])
    assert (done["score"], done["passed"], done["within_time"]) == (74.0, 1, 1)     # .8*80 + .2*50
    assert quiz.attempts(app, "assess-c-01-quiz")[0]["mode"] == "assessment"
    late = assessments.start_attempt(app, exam)
    assessments.grade_quiz_part(app, late["id"], 0, ANSWERS)
    clock.advance(minutes=61)
    done = assessments.finish_attempt(app, late["id"])
    assert (done["score"], done["passed"], done["within_time"]) == (80.0, 0, 0)     # late never passes


def test_interview(app, clock):
    session = interview.assemble_mock(app, {"c-language": 2}, seed=1, time_limit_minutes=5)
    assert session["shortfall"] == {"c-language": 1}
    qid = session["question_ids"][0]
    assert interview.load_question(app, qid)["answer"] == "model-answer"
    assert interview.record_practice(app, qid, [1], 3, session_id=session["id"])["missed"] == ["p1"]
    with pytest.raises(ValueError):
        interview.record_practice(app, qid, [2])
    clock.advance(minutes=6)
    summary = interview.finish_session(app, session["id"])["summary"]
    assert (summary["coverage_pct"], summary["within_time"]) == (50.0, False)
    assert interview.stats_by_category(app)[0]["coverage_pct"] == 50.0
    assert "answer" not in content.interview_questions(app)[0]
