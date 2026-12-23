import json

import build_index


def run(vault, *extra):
    return build_index.main(["--vault", str(vault.root), *extra])


def test_outputs(vault):
    vault.note("c/alpha.md", "Alpha is e.g. the first letter of the Greek alphabet. Second.\n\n"
               "## Code\n\n```c\n# not a heading [[x]]\n```\n\n## Code\n\nSee [[beta|B]] [[gone]].")
    vault.note("_meta/templates/note.md", "t", related="")
    assert run(vault) == 0
    index = json.loads((vault.root / "_meta/index.json").read_text())
    notes = {n["id"]: n for n in index["notes"]}
    assert set(notes) == {"kb-home", "kb-moc-c", "kb-moc-rtos", "kb-alpha", "kb-beta"}
    alpha = notes["kb-alpha"]
    assert alpha["summary"] == "Alpha is e.g. the first letter of the Greek alphabet."
    assert alpha["outbound_links"] == ["kb-beta", "kb-home"]
    assert alpha["unresolved_links"] == ["gone"]
    assert alpha["backlinks"] == ["kb-beta", "kb-moc-c"]
    assert alpha["headings"] == ["Alpha", "Code", "Code", "Related"]
    assert {p["id"] for p in index["planned_missing"]} == {"kb-gamma-planned", "kb-delta"}

    chunks = [json.loads(s) for s in (vault.root / "_meta/chunks.jsonl").read_text().splitlines()]
    assert len({c["id"] for c in chunks}) == len(chunks)
    mine = [c for c in chunks if c["note_id"] == "kb-alpha"]
    assert [c["heading_path"] for c in mine] == [
        ["Alpha"], ["Alpha", "Code"], ["Alpha", "Code"], ["Alpha", "Related"]]
    assert "[[x]]" in mine[1]["text"] and mine[2]["text"] == "See B gone."

    text = (vault.root / "INDEX.md").read_text()
    assert "[Alpha](c/alpha.md)" in text and "gamma-planned" in text


def test_inline_code_survives_link_and_emphasis_stripping(vault):
    vault.note("c/alpha.md", "A **void** pointer is `void *`, written `[[x]]`; see [[beta|*B*]] now.")
    notes, _ = build_index.generate(vault.root)
    record = next(n for n in json.loads(notes["_meta/index.json"])["notes"] if n["id"] == "kb-alpha")
    assert record["summary"] == "A void pointer is `void *`, written `[[x]]`; see B now."
    assert "`void *`, written `[[x]]`; see *B* now." in notes["_meta/chunks.jsonl"]


def test_check_detects_staleness_and_is_stable(vault):
    assert run(vault, "--check") == 1
    assert not (vault.root / "INDEX.md").exists()
    assert run(vault) == 0
    assert run(vault, "--check") == 0
    vault.note("c/alpha.md", "Changed.")
    assert run(vault, "--check") == 1


def test_partial_vault_does_not_crash(tmp_path):
    (tmp_path / "bad.md").write_text("---\n: [\n---\ntext\n")
    assert build_index.main(["--vault", str(tmp_path)]) == 0
