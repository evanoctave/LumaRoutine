import find_duplicates as fd

TEXT = " ".join(f"word{i}" for i in range(60))
FILLER = " ".join(f"other{i}" for i in range(600))


def analyse(vault, **kw):
    return fd.analyse(vault.root, vault.base / "textbooks", **kw)


def test_clean(vault):
    result = analyse(vault)
    assert result["names"] == [] and result["similar"] == []


def test_name_clashes(vault):
    vault.note("c/alpha.md", "one", title="Same Name", extra="aliases: [beta]\n")
    vault.note("c/beta.md", "two", title="Same  name")
    vault.note("rtos/delta.md", "three", ident="kb-alpha")
    found = {(d["kind"], d["value"]) for d in analyse(vault)["names"]}
    assert ("duplicate-id", "kb-alpha") in found
    assert ("duplicate-alias", "beta") in found
    assert ("duplicate-title", "same name") in found
    assert fd.main(["--vault", str(vault.root)]) == 1


def test_near_duplicate_notes_ranked(vault):
    vault.note("c/alpha.md", TEXT)
    vault.note("c/beta.md", TEXT)
    vault.note("rtos/delta.md", TEXT.replace("word30", "changed"))
    pairs = analyse(vault)["similar"]
    assert (pairs[0]["a"], pairs[0]["b"], pairs[0]["jaccard"]) == ("c/alpha.md", "c/beta.md", 1.0)
    assert len(pairs) == 3 and pairs[1]["jaccard"] < 1.0
    assert fd.main(["--vault", str(vault.root)]) == 0
    assert fd.main(["--vault", str(vault.root), "--strict"]) == 1


def test_note_copied_from_chapter_found_by_containment(vault):
    vault.note("c/alpha.md", TEXT)
    chapter = vault.base / "textbooks" / "01-part" / "01-ch" / "README.md"
    chapter.parent.mkdir(parents=True)
    chapter.write_text(f"# Chapter\n\n{TEXT}\n\n{FILLER}\n")
    pairs = analyse(vault)["similar"]
    assert len(pairs) == 1 and pairs[0]["b"] == "textbooks/01-part/01-ch/README.md"
    assert pairs[0]["jaccard"] < 0.2 and pairs[0]["containment"] > 0.8


def test_code_ignored_unless_requested(vault):
    block = f"```\n{TEXT}\n```"
    vault.note("c/alpha.md", block)
    vault.note("c/beta.md", block)
    assert analyse(vault)["similar"] == []
    assert analyse(vault, include_code=True)["similar"]
