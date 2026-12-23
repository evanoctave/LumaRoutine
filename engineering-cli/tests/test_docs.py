"""The documentation is part of the contract with other contributors: keep it complete."""
import importlib
import sys
from pathlib import Path

from eng.core import db

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gen_core_api  # noqa: E402


def test_data_model_documents_every_column(app):
    text = (ROOT / "docs/DATA_MODEL.md").read_text(encoding="utf-8")
    for table in db.USER_TABLES:
        section = text.split(f"\n### {table}", 1)[1].split("\n##", 1)[0]
        missing = [c for c in db.table_columns(app.conn, table) if f"`{c}`" not in section]
        assert not missing, f"{table}: {missing}"


def test_core_api_lists_every_public_function():
    text = (ROOT / "docs/CORE_API.md").read_text(encoding="utf-8")
    for name in gen_core_api.MODULES:
        section = text.split(f"\n## eng.core.{name}\n", 1)[1].split("\n## ", 1)[0]
        for obj, _ in gen_core_api.public(importlib.import_module(f"eng.core.{name}")):
            assert f"`{obj}(" in section or f"`{obj}`" in section, f"{name}.{obj}: run tools/gen_core_api.py"
