import io
import subprocess
import sys
from pathlib import Path

import pytest

from conftest import CH1, CH2, RIGHT, write
from eng import cli as cli_module
from eng import commands
from eng.core import textutil


def test_discovery_and_help(cli, capsys):
    names = [n for n, _ in cli_module.discover(io.StringIO())]
    assert {"challenge", "index", "lab", "learn", "quiz", "review", "search", "status"} <= set(names)
    assert not any(n.startswith("_") for n in names)
    for name in names:
        with pytest.raises(SystemExit) as stop:
            cli(name, "--help")
        assert stop.value.code == 0
    assert "usage: eng" in capsys.readouterr().out
    assert cli().code == 2


def test_new_command_modules_are_found_and_broken_ones_isolated(tmp_path, monkeypatch, cli):
    write(tmp_path, "zz_extra.py", "def register(s):\n    p = s.add_parser('zz-extra')\n"
          "    p.set_defaults(func=lambda a, ctx: ctx.print('hi') or 4)\n")
    write(tmp_path, "zz_broken.py", "raise RuntimeError('boom')\n")
    monkeypatch.setattr(commands, "__path__", [*commands.__path__, str(tmp_path)])
    result = cli("zz-extra")
    assert (result.code, result.out) == (4, "hi\n") and "zz_broken" in result.err


def test_index(cli, repo):
    assert cli("index", "--strict").code == 0
    write(repo, "knowledge-base/c/x.md", "---\nid: kb-x\ntitle: X\n---\n# X\n[[gone]]\n")
    result = cli("index", "--strict")
    assert result.code == 1 and "[[gone]]" in result.out
    assert cli("index", "--json").json()["counts"]["chapter"] == 2


def test_search(cli):
    assert "[quokka]" in cli("search", "quokka").out
    assert cli("search", "quokka", "--kind", "note").code == 1
    assert cli("search", "quokka", "--json").json()[0]["item_id"] == CH1


def test_learn(cli, repo):
    assert "[ ]  1.01  Basics" in cli("learn").out
    assert cli("learn", "show", "1.01", "--path").out.strip().endswith("01-basics/README.md")
    assert cli("learn", "list", "--json").json()[0]["reading"] == 0        # --path changed nothing
    shown = cli("learn", "show", "1.01")
    assert "quokka" in shown.out and "domain:" not in shown.out
    assert cli("learn", "next", "--json").json()["status"] == "reading"
    assert "eng quiz" in cli("learn", "mark", "1.01", "read").out
    assert CH2 in cli("learn", "next").out
    assert "[x]  ex01" in cli("learn", "exercises", "1.01", "--done", "1").out
    assert cli("learn", "show", "9.99").code == 2


def test_quiz_pass(cli):
    result = cli("quiz", "1.01", stdin=RIGHT)
    assert result.code == 0 and "Quiz passed." in result.out and "Because y." in result.out
    assert "passed" in cli("quiz", CH1, "--history").out
    assert "No wrong answers" in cli("quiz", CH1, "--retry-wrong").out


def test_quiz_invalid_input_reprompts_and_retry(cli):
    result = cli("quiz", "1.01", stdin="q\na\na c\nt\n?\n3.3 V\n3.3\n")
    assert "choose between a and c" in result.out and "not a number" in result.out and "3/5" in result.out
    retry = cli("quiz", "1.01", "--retry-wrong", "--json", stdin="b\nvolatile\n")
    assert retry.json()["mode"] == "retry-wrong" and retry.json()["correct"] == 2 and "Question 1/2" in retry.err


def test_quiz_stopped_early_is_practice(cli):
    assert "nothing recorded" in cli("quiz", "1.01").out
    result = cli("quiz", "1.01", stdin="b\n:q\n")
    assert "1/1" in result.out and "practice" in result.out and "Quiz passed" not in result.out
    assert cli("quiz", "1.01", "--history", "--json").json()[0]["mode"] == "subset"


def test_quiz_seed(cli):
    first, second = (cli("quiz", "1.01", "-n", "2", "--seed", "5").out for _ in range(2))
    assert first == second and "Order seed: 5" in first


def test_review(cli):
    assert "no chapter with flashcards is started" in cli("review").out
    # c01 good; c02 again -> comes back in the session, good on the repeat; bad grade re-prompts
    result = cli("review", "--deck", "1.01", "--new", "2", stdin="\n9\ng\n\na\n\ng\n")
    assert result.code == 0 and "Reviewed 2 card(s), recalled 1" in result.out and "grade with 0-5" in result.out
    assert result.out.index("front 1") < result.out.index("back 1") and "[again]" in result.out
    stats = cli("review", "--stats", "--json").json()
    assert stats["decks"][0]["introduced"] == 2 and stats["summary"]["new_today"] == 2     # the repeat is not a review
    stopped = cli("review", "--deck", "1.01", "--json", stdin="\n5\n:q\n")
    assert len(stopped.json()["reviewed"]) == 1 and stopped.json()["remaining"] == 2


def test_challenge_flow(cli, home):
    assert "2 challenge(s)" in cli("challenge", "list", "--kind", "debugging").out
    assert "Sums come out wrong" in cli("challenge", "show", "dbg-001").out
    assert cli("challenge", "test", "dbg-001").code == 1
    started = cli("challenge", "start", "dbg-001")
    assert started.code == 0 and "edit: src/add.py" in started.out
    failed = cli("challenge", "test", "dbg-001")
    assert failed.code == 1 and "FAILED" in failed.out
    locked = cli("challenge", "solution", "dbg-001")
    assert locked.code == 1 and "locked" in locked.err and "xyzzy" not in locked.out
    assert "secret hint 1" in cli("challenge", "hint", "dbg-001").out
    assert "secret hint 2" not in cli("challenge", "hint", "dbg-001", "--again").out
    (home / "workspaces/dbg-001-adder/src/add.py").write_text("def add(a, b):\n    return a + b\n")
    passed = cli("challenge", "test", "dbg-001", "--json")
    assert passed.code == 0 and passed.json()["newly_solved"]
    assert "xyzzy-spoiler" in cli("challenge", "solution", "dbg-001").out
    status = cli("challenge", "status", "dbg-001", "--json").json()
    assert status["status"] == "solved" and status["work"]["hints_at_solve"] == 1 and len(status["runs"]) == 2
    assert "solved" in cli("challenge", "status").out


def test_challenge_giveup_and_reset_ask_first(cli):
    cli("challenge", "start", "dbg-002")
    assert cli("challenge", "giveup", "dbg-002").code == 2                  # EOF is not consent
    assert cli("challenge", "giveup", "dbg-002", stdin="n\n").code == 2
    assert cli("challenge", "reset", "dbg-002", stdin="y\n").code == 0
    assert cli("challenge", "giveup", "dbg-002", stdin="y\n").code == 0
    assert "already gave up" in cli("challenge", "giveup", "dbg-002").out
    assert cli("challenge", "solution", "dbg-002").code == 0
    assert cli("challenge", "giveup", "dbg-001", "--yes").code == 1         # never started
    assert cli("challenge", "reset", "dbg-001", "--yes").code == 1


def test_lab(cli):
    assert "hw-lab-01-led" in cli("lab", "list", "--track", "hardware").out
    assert "SAFETY: 3.3 V only" in cli("lab", "show", "hw-lab-01").out
    assert cli("lab", "start", "hw-lab-01").code == 0
    assert cli("lab", "test", "hw-lab-01").code == 1
    silent = cli("lab", "done", "hw-lab-01")
    assert silent.code == 1 and "--physical" in silent.err
    done = cli("lab", "done", "hw-lab-01", "--note", "blinks", stdin="maybe\nyes\n")
    assert "answer yes or no" in done.out and "physical hardware: yes" in done.out
    assert cli("lab", "done", "hw-lab-01", "--physical", "no", "--json").json()["physically_validated"] == 0


def test_status(cli):
    empty = cli("status")
    assert empty.code == 0 and "No evidence yet" in empty.out and "\x1b[" not in empty.out
    cli("quiz", "1.01", stdin=RIGHT)
    data = cli("status", "--json").json()
    assert data["streak"]["current"] == 1 and data["parts"][0]["quiz_passed"] == 1
    assert data["domains"][0]["with_evidence"] == 1 and data["recommendations"]


def test_errors(cli, tmp_path, capsys):
    assert cli("quiz", "nope").code == 2
    out, err = io.StringIO(), io.StringIO()
    code = cli_module.main(["--root", str(tmp_path), "--home", str(tmp_path / "h"), "status"], io.StringIO(), out, err)
    assert code == 3 and "ENGOS_ROOT" in err.getvalue()


def test_module_entry_point_and_closed_pipe(repo, home):
    package = Path(cli_module.__file__).resolve().parent.parent
    base = f"PYTHONPATH='{package}' '{sys.executable}' -m eng --root '{repo}' --home '{home}'"
    run = subprocess.run(f"{base} learn show 1.01 | head -n 1", shell=True, capture_output=True, text=True, timeout=60)
    assert run.stdout.startswith("# Basics") and "Traceback" not in run.stderr


def test_textutil_edge_cases():
    meta, body, problem = textutil.split_front_matter("no front matter")
    assert (meta, body, problem) == ({}, "no front matter", None)
    assert textutil.wikilinks("[[a]] [[b|c]] [[d#e]] `[[code]]`") == ["a", "b", "d"]
    assert textutil.headings("# A\n```\n# not\n```\n## B\n") == [(1, "A"), (2, "B")]
