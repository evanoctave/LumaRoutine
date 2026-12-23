"""Fixture vault for the knowledge-base script tests."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

MANIFEST = """\
home: HOME
mocs: [moc-c, moc-rtos]
groups:
  c: {dir: c, moc: moc-c, notes: [alpha, beta, gamma-planned]}
  rtos: {dir: rtos, moc: moc-rtos, notes: [delta]}
"""


class Vault:
    def __init__(self, base: Path) -> None:
        self.base = base
        self.root = base / "vault"
        self.root.mkdir()

    def write(self, rel: str, text: str) -> Path:
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def note(self, rel: str, body: str = "", *, related: str = "- [[HOME]]\n",
             type: str = "note", ident: str = "", title: str = "", extra: str = "") -> Path:
        stem = Path(rel).stem
        ident = ident or f"kb-{stem.lower()}"
        title = title or stem.title()
        tail = f"\n## Related\n\n{related}" if related else ""
        return self.write(rel, f"---\nid: {ident}\ntitle: {title}\ntype: {type}\ndomain: c\n"
                               f"tags: [t]\n{extra}---\n\n# {title}\n\n{body}\n{tail}")


@pytest.fixture
def vault(tmp_path: Path) -> Vault:
    """A small clean vault: HOME -> moc-c -> alpha, beta."""
    v = Vault(tmp_path)
    v.write("_meta/vault-manifest.yaml", MANIFEST)
    v.note("00-maps/HOME.md", "[[moc-c]] [[moc-rtos]]", type="moc", related="")
    v.note("00-maps/moc-c.md", "- [[alpha]]\n- [[beta|the second]]", type="moc", related="")
    v.note("00-maps/moc-rtos.md", "Nothing yet.", type="moc", related="")
    v.note("c/alpha.md", "Alpha is the first letter of the Greek alphabet. See [[beta]].")
    v.note("c/beta.md", "Beta follows alpha.", related="- [[alpha]]\n")
    return v
