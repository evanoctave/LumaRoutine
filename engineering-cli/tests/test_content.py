import os

import pytest

from conftest import CH1, CH2, write
from eng.core import chapters, content, search
from eng.core.errors import NotFoundError, RepoNotFoundError
from eng.core.paths import find_repo_root, user_dirs


def test_counts_and_links(app):
    report = content.build_index(app)
    assert report.problems == []
    c = report.counts
    assert (c["part"], c["chapter"], c["planned_chapters"], c["note"], c["challenge"], c["lab"]) == (1, 2, 3, 2, 2, 1)
    assert (c["assessment"], c["template"], c["library"], c["flashcards"], c["interview_questions"]) == (1, 1, 1, 5, 1)
    one = chapters.get_chapter(app, "1.1")
    assert (one.id, one.quiz_id, one.deck_id, one.bank_id, one.has_solutions) == (
        CH1, f"{CH1}-quiz", f"{CH1}-cards", f"iq-{CH1}", True)
    assert content.links_from(app, "kb-volatile-keyword", "wikilink") == [("kb-pointer", "wikilink")]
    assert content.backlinks(app, "kb-pointer") == [("kb-volatile-keyword", "wikilink")]
    assert ("dbg-001-adder", "skill") in content.backlinks(app, CH1)


def test_incremental(app, repo):
    first = content.build_index(app)
    assert first.files_parsed == first.files_seen and first.rebuilt
    again = content.build_index(app)
    assert (again.files_parsed, again.files_removed, again.rebuilt) == (0, 0, False)
    path = repo / "knowledge-base/c/pointer.md"
    path.write_text(path.read_text() + "\nwombat\n")
    assert content.build_index(app).files_parsed == 1
    assert [h.item_id for h in search.search(app, "wombat")] == ["kb-pointer"]
    path.unlink()
    report = content.build_index(app)
    assert report.files_removed == 1 and any("[[pointer]]" in p.message for p in report.problems)
    assert content.build_index(app, full=True).rebuilt


def test_malformed_files_are_reported_not_raised(app, repo):
    write(repo, "textbooks/01-c/02-pointers/quiz.yaml", "quiz_id: [unclosed\n")
    write(repo, "textbooks/01-c/02-pointers/flashcards.yaml", "- just\n- a list\n")
    write(repo, "debugging-arena/challenges/003-bad/challenge.yaml", "id: dbg-001-adder\ntitle: dup\n")
    write(repo, "debugging-arena/challenges/004-bad/challenge.yaml",
          "id: dbg-004\nkind: debugging\ncommands: {test: 'true'}\nskills: [tb-9-99-nope]\nfiles: 7\nplatforms: 3\n")
    write(repo, "knowledge-base/c/broken.md", "---\nid: [\n---\n# Broken\n\n[[nowhere]]\n")
    (repo / "knowledge-base/c/binary.md").write_bytes(b"\xff\xfe\x00")
    write(repo, "assessments/x/a2/assessment.yaml", "id: a2\nparts: nope\n")
    write(repo, "assessments/x/a3/quiz.yaml", "quiz_id: a3-quiz\nquestions: [{id: q1}, 3, "
          "{id: ok, type: truefalse, prompt: p, answer: true}]\n")
    write(repo, "hardware-labs/02/lab.yaml", "")
    report = content.build_index(app)
    text = "\n".join(f"{p.path}: {p.message}" for p in report.problems)
    for expected in ("02-pointers/quiz.yaml", "02-pointers/flashcards.yaml", "duplicate id 'dbg-001-adder'",
                     "tb-9-99-nope", "broken.md", "a2/assessment.yaml", "question #1", "hardware-labs/02/lab.yaml"):
        assert expected in text
    assert content.get_item(app, "dbg-001-adder").path.startswith("debugging-arena/challenges/001")
    assert content.get_item(app, "a3-quiz").data["n_questions"] == 1


def test_resolve(app):
    assert content.resolve(app, "002-add", "challenge").id == "dbg-002-adder"
    with pytest.raises(NotFoundError, match="several"):
        content.resolve(app, "adder", "challenge")
    with pytest.raises(NotFoundError, match="Did you mean"):
        content.resolve(app, "tb-1-02-pointesr", "chapter")


@pytest.mark.parametrize("fts", [True, False])
def test_search(app, monkeypatch, fts):
    if not fts:
        monkeypatch.setenv("ENGOS_DISABLE_FTS", "1")
    content.build_index(app)
    assert fts is False or content.search_mode(app.conn) == "fts5"
    hits = search.search(app, "quokka")
    assert [h.item_id for h in hits] == [CH1] and "[quokka]" in hits[0].snippet and hits[0].domain == "c"
    assert {h.kind for h in search.search(app, "zebrafish", kinds=["question"], domain="c")} == {"question"}
    assert search.search(app, "quokka", domain="linux") == []
    # Answers must never leak through search; odd punctuation must never raise.
    for query in ("xyzzy", "secret hint", "model-answer", '"', "a AND (", "*", "%"):
        assert not any("solution" in h.path for h in search.search(app, query))
    assert search.search(app, "xyzzy") == search.search(app, "model-answer") == []


def test_roots(repo, tmp_path):
    assert find_repo_root(repo / "docs", {}) == repo.resolve()
    assert find_repo_root(tmp_path, {"ENGOS_ROOT": str(repo)}) == repo.resolve()
    with pytest.raises(RepoNotFoundError, match="ENGOS_ROOT"):
        find_repo_root(repo, {"ENGOS_ROOT": str(tmp_path)})
    assert user_dirs({"ENGOS_HOME": str(tmp_path)}).db_path == tmp_path.resolve() / "engos.db"
    assert user_dirs({}).home.name == ".engineering-os"


def test_reading_status_order_and_exercises(app):
    assert [c.id for c in chapters.suggested_order(app)] == [CH1, CH2]
    chapters.set_status(app, CH2, "reading")
    assert chapters.next_chapter(app).id == CH2                 # finish what is being read first
    chapters.set_status(app, CH2, "read")
    assert chapters.next_chapter(app).id == CH1
    overview = chapters.parts_overview(app)[0]
    assert (overview["planned"], overview["written"], overview["read"]) == (3, 2, 1)
    chapters.set_exercise(app, chapters.get_chapter(app, CH1), "2")
    assert [(e["key"], e["done"]) for e in chapters.list_exercises(app, chapters.get_chapter(app, CH1))] == [
        ("ex01", False), ("ex02", True)]


def test_home_is_private(app):
    assert os.stat(app.dirs.home).st_mode & 0o077 == 0
