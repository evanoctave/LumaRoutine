import json

import validate_links


def run(vault, *extra):
    return validate_links.main(["--vault", str(vault.root), *extra])


def kinds(vault, strict=False, level=None):
    findings, _, _ = validate_links.check(vault.root, strict)
    return sorted(f["kind"] for f in findings if level in (None, f["level"]))


def test_clean_vault(vault):
    assert kinds(vault) == []
    assert run(vault) == 0


def test_link_forms_resolve_and_code_is_ignored(vault):
    vault.note("c/alpha.md", "## Use `x`\n\n[[beta]] [[beta|b]] [[BETA#Related]] "
               "[[alpha#Use x|here]] [[#Use x]] [[c/beta]]\n\n"
               "| t |\n|---|\n| [[beta\\|piped]] |\n\n"
               "Inline `[[nodiscard]]`, <!-- [[nope]] -->\n\n```bash\n[[ -f x ]]\n```\n"
               "~~~~\n~~~\n[[still-code]]\n~~~~\n")
    assert kinds(vault) == []


def test_unknown_is_error_planned_is_warning(vault):
    vault.note("c/alpha.md", "[[nowhere]] [[gamma-planned]]")
    assert kinds(vault, level="error") == ["unknown-link"]
    assert kinds(vault, level="warning") == ["planned-link"]
    assert run(vault) == 1


def test_strict_promotes_planned(vault):
    vault.note("c/alpha.md", "[[gamma-planned]]")
    assert run(vault) == 0
    assert run(vault, "--strict") == 1


def test_duplicate_name_and_ambiguous_link(vault):
    vault.note("rtos/alpha.md", "Again.")
    found = kinds(vault, level="error")
    assert "duplicate-name" in found and "ambiguous-link" in found


def test_id_and_front_matter(vault):
    vault.note("c/alpha.md", "x", ident="kb-other")
    vault.write("c/beta.md", "# No front matter\n\n## Related\n\n- [[alpha]]\n")
    assert kinds(vault, level="error") == ["front-matter", "id-mismatch"]


def test_related_required_except_glossaries(vault):
    vault.note("c/alpha.md", "x", related="")
    vault.note("c/beta.md", "x", related="nothing\n")
    vault.note("glossary/glossary-x.md", "x", related="", type="glossary")
    vault.note("00-maps/moc-c.md", "[[alpha]] [[beta]] [[glossary-x]]", type="moc", related="")
    assert kinds(vault, level="error") == ["missing-related"]
    assert "related-empty" in kinds(vault, level="warning")


def test_orphan_and_unwritten_map(vault):
    vault.note("c/gamma-planned.md", "x")
    assert kinds(vault, level="error") == ["orphan"]
    vault.note("c/gamma-planned.md", "x")
    vault.note("00-maps/moc-c.md", "[[alpha]] [[beta]] [[gamma-planned]]", type="moc", related="")
    (vault.root / "00-maps/moc-rtos.md").unlink()
    vault.note("rtos/delta.md", "x")
    assert kinds(vault, level="error") == []
    assert kinds(vault, level="warning") == ["map-not-written", "planned-link"]


def test_relative_markdown_links(vault):
    (vault.base / "textbooks").mkdir()
    (vault.base / "textbooks" / "ch.md").write_text("x")
    vault.note("c/alpha.md", "[ok](../../textbooks/ch.md#a) [web](https://example.com) "
               "[later](gamma-planned.md) [bad](../../textbooks/none.md)\n\n[r]: missing.png")
    assert kinds(vault, level="error") == ["broken-md-link", "broken-md-link"]
    assert kinds(vault, level="warning") == ["planned-link"]


def test_templates_are_exempt(vault):
    vault.note("_meta/templates/note.md", "`[[x]]`", related="")
    assert kinds(vault) == []


def test_path_limit_and_json(vault, capsys):
    vault.note("c/alpha.md", "[[nowhere]]")
    assert run(vault, str(vault.root / "c" / "beta.md")) == 0
    capsys.readouterr()
    assert run(vault, str(vault.root / "c"), "--json") == 1
    out = json.loads(capsys.readouterr().out)
    assert out["files"] == 2 and out["errors"][0]["target"] == "nowhere"
