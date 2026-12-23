import json
import sqlite3
import tarfile
from datetime import date, timedelta

import pytest

from conftest import CH1
from eng.core import activity, backup, career, challenges, chapters, content, db, export, projects, srs
from eng.core.app import load_config, open_app
from eng.core.errors import ConfirmationRequired, ContentError, DatabaseError, NotFoundError


# ---------------------------------------------------------------- database
def test_migration_from_every_older_version(tmp_path):
    for old in range(1, db.LATEST_VERSION):
        path = tmp_path / f"v{old}.db"
        conn = db.connect(path)
        assert db.migrate(conn, target=old) == list(range(1, old + 1))
        db.insert(conn, "quiz_attempts", {
            "quiz_id": "q", "mode": "full", "started_at": "t", "finished_at": "t", "day": "2026-01-01",
            "quiz_size": 1, "total": 1, "answered": 1, "correct": 1, "score_pct": 100.0})
        conn.close()
        backups = tmp_path / f"b{old}"
        conn = db.open_database(path, backups)
        assert db.schema_version(conn) == db.LATEST_VERSION
        assert db.scalar(conn, "SELECT quiz_id FROM quiz_attempts") == "q"
        assert all(db.table_exists(conn, t) for t in db.USER_TABLES)
        snapshot = sqlite3.connect(next(backups.glob(f"pre-migration-v{old}-*.sqlite3")))
        assert snapshot.execute("PRAGMA user_version").fetchone()[0] == old
        snapshot.close()
        conn.close()


def test_failed_migration_rolls_back(tmp_path, monkeypatch):
    conn = db.connect(tmp_path / "x.db")
    db.migrate(conn)
    monkeypatch.setattr(db, "MIGRATIONS", [*db.MIGRATIONS, ("bad", ["CREATE TABLE extra (x)", "NOT SQL"])])
    monkeypatch.setattr(db, "LATEST_VERSION", db.LATEST_VERSION + 1)
    with pytest.raises(sqlite3.DatabaseError):
        db.migrate(conn)
    assert db.schema_version(conn) == db.LATEST_VERSION - 1 and not db.table_exists(conn, "extra")


def test_newer_or_damaged_database_is_left_alone(tmp_path):
    conn = db.connect(tmp_path / "new.db")
    conn.execute("PRAGMA user_version = 99")
    conn.close()
    with pytest.raises(DatabaseError, match="newer version"):
        db.open_database(tmp_path / "new.db")
    (tmp_path / "bad.db").write_bytes(b"this is not a database at all" * 100)
    with pytest.raises(DatabaseError, match="Cannot open"):
        db.open_database(tmp_path / "bad.db")


def test_connection_settings_and_nested_transactions(app):
    assert app.conn.execute("PRAGMA foreign_keys").fetchone()[0] == 1
    assert app.conn.execute("PRAGMA journal_mode").fetchone()[0] == "wal"
    with db.transaction(app.conn):
        activity.log_event(app, "outer")
        with pytest.raises(RuntimeError), db.transaction(app.conn):
            activity.log_event(app, "inner")
            raise RuntimeError
    assert [e["kind"] for e in activity.recent(app)] == ["outer"]


def test_every_user_table_is_listed(app):
    names = {r[0] for r in app.conn.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE "
                                            "'idx_%' AND name NOT LIKE 'sqlite_%'")}
    assert names == set(db.USER_TABLES)


def test_malformed_config_falls_back(tmp_path):
    path = tmp_path / "config.json"
    path.write_text("{nope")
    config, problem = load_config(path)
    assert config["new_cards_per_day"] == 15 and "not valid JSON" in problem and path.read_text() == "{nope"


# ---------------------------------------------------------------- streak
def test_streak():
    today = date(2027, 1, 10)
    days = [today - timedelta(days=n) for n in (9, 8, 7, 6, 2, 1)]
    s = activity.compute_streak(days, today)
    assert (s.current, s.longest, s.studied_today) == (2, 4, False)
    assert activity.compute_streak([*days, today], today).current == 3
    assert activity.compute_streak(days, today + timedelta(days=1)).current == 0
    assert activity.compute_streak([], today).longest == 0


# ---------------------------------------------------------------- projects and career
def test_projects(app):
    p = projects.create_project(app, "SENTINEL", target_date="2027-05-15")
    with pytest.raises(projects.InvalidValueError, match="already exists"):
        projects.create_project(app, "SENTINEL")
    late = projects.add_milestone(app, p["id"], "Phase 2", "2027-03-01")
    soon = projects.add_milestone(app, p["id"], "Phase 1", "2027-02-01")
    task = projects.add_task(app, p["id"], "probe", 1, "2027-01-01", soon["id"])
    projects.add_task(app, p["id"], "docs", 3)
    assert [t["overdue"] for t in projects.list_tasks(app, open_only=True)] == [True, False]
    projects.log_time(app, 90, task_id=task["id"])
    row = projects.list_projects(app, "active")[0]
    assert (row["open_tasks"], row["minutes"], row["next_milestone"]["title"]) == (2, 90, "Phase 1")
    projects.update_milestone(app, soon["id"], status="done")
    projects.update_task(app, task["id"], status="done")
    assert projects.next_milestone(app, p["id"])["id"] == late["id"]
    assert projects.update_project(app, p["id"], status="done")["finished_on"] == "2027-01-10"
    for bad in (lambda: projects.log_time(app, 0), lambda: projects.add_task(app, p["id"], "x", 9),
                lambda: projects.add_task(app, p["id"], " "), lambda: projects.update_project(app, p["id"], nope=1),
                lambda: projects.add_milestone(app, p["id"], "m", "soon")):
        with pytest.raises(projects.InvalidValueError):
            bad()
    with pytest.raises(ConfirmationRequired):
        projects.delete_project(app, p["id"])
    projects.delete_project(app, p["id"], confirm=True)
    assert projects.list_tasks(app) == [] and projects.time_totals(app)[0]["minutes"] == 90


def test_career(app):
    a = career.add_application(app, "ACME", "Firmware intern", date="2027-07-01")
    a = career.set_application_status(app, a["id"], "interview", "2027-08-01")
    a = career.set_application_status(app, a["id"], "applied", "2027-07-05")       # back-filled later
    assert a["status"] == "interview" and [h["status"] for h in a["history"]] == ["planned", "applied", "interview"]
    assert career.pipeline(app)["interview"] == 1
    career.add_contact(app, "Sam", application_id=a["id"])
    career.delete_application(app, a["id"], confirm=True)
    assert career.list_contacts(app)[0]["application_id"] is None
    with pytest.raises(NotFoundError):
        career.get_application(app, a["id"])


def test_accomplishments_never_invent(app):
    a = career.add_accomplishment(app, "Wrote a driver", tags=["c", "c", " "])
    assert a["metric_value"] is None and a["result"] == "" and a["verified_by_me"] is False and a["tags"] == ["c"]
    assert a["missing"] == ["situation", "action", "result", "metric_value", "evidence"]
    assert career.update_accomplishment(app, a["id"], verified_by_me=True)["verified_by_me"]
    assert career.update_accomplishment(app, a["id"], tags=["spi"])["verified_by_me"]
    assert not career.update_accomplishment(app, a["id"], result="20 % faster")["verified_by_me"]


# ---------------------------------------------------------------- export and backup
def populate(app):
    chapters.set_status(app, CH1, "read")
    srs.record_review(app, f"{CH1}-cards", "c01", 4)
    challenges.start(app, challenges.get_workable(app, "dbg-001-adder"))
    p = projects.create_project(app, "P")
    projects.add_task(app, p["id"], "t")
    career.add_accomplishment(app, "Did Ä thing")


def tables(app):
    return {k: v for k, v in export.export_data(app)["tables"].items() if k != "events"}


def test_export_import_round_trip(app, repo, tmp_path, clock):
    populate(app)
    path = export.export_to_file(app, tmp_path / "out/e.json")
    assert path.stat().st_mode & 0o077 == 0
    with pytest.raises(ConfirmationRequired):
        export.export_to_file(app, path)
    with open_app(root=repo, home=tmp_path / "home2", environ={}, clock=clock) as other:
        assert export.import_from_file(other, path)["safety_backup"] is None      # empty target: no question asked
        mine, theirs = export.export_data(app)["tables"], export.export_data(other)["tables"]
        assert theirs["work_items"][0]["workspace"].startswith(str(other.dirs.home))
        mine.pop("work_items"), theirs.pop("work_items")
        assert mine == theirs
        with pytest.raises(ConfirmationRequired):
            export.import_from_file(other, path)
        assert export.import_from_file(other, path, confirm=True)["safety_backup"]


def test_bad_imports_change_nothing(app):
    populate(app)
    good, before = export.export_data(app), tables(app)
    orphan = json.loads(json.dumps(good))
    orphan["tables"]["tasks"][0]["project_id"] = 999
    for bad in ([], {}, {**good, "schema_version": 99}, {**good, "tables": {"evil": []}},
                {**good, "tables": {"tasks": [{"nope": 1}]}}, orphan):
        with pytest.raises(ContentError):
            export.import_data(app, bad, confirm=True)
        assert tables(app) == before


def test_import_from_older_schema(app):
    populate(app)
    old = export.export_data(app)
    old["schema_version"] = 1
    for table in ("projects", "tasks", "accomplishments"):
        del old["tables"][table]
    export.import_data(app, old, confirm=True)
    assert projects.list_projects(app) == [] and chapters.get_status(app, CH1) == "read"


def test_backup_restore_round_trip(app, clock):
    populate(app)
    work = challenges.workspace_path(app, "dbg-001-adder")
    (work / "src/add.py").write_text("my work")
    (work / "inside").symlink_to("src/add.py")
    (work / "outside").symlink_to("/etc/passwd")
    app.dirs.config_path.write_text('{"new_cards_per_day": 7}')
    before = tables(app)
    made = backup.create_backup(app)
    assert made["skipped"] == ["workspaces/dbg-001-adder/outside"]
    assert backup.verify_backup(backup.find_backup(app, "latest"))["ok"]
    with tarfile.open(made["path"]) as tar:
        assert not any(".trash" in n for n in tar.getnames())

    clock.advance(hours=1)
    chapters.set_status(app, CH1, "unread")
    projects.create_project(app, "later")
    (work / "src/add.py").write_text("changed")
    app.dirs.config_path.write_text("{}")
    with pytest.raises(ConfirmationRequired):
        backup.restore_backup(app, backup.find_backup(app, made["name"]))
    result = backup.restore_backup(app, backup.find_backup(app, made["name"]), confirm=True)
    assert tables(app) == before and (work / "src/add.py").read_text() == "my work"
    assert app.config["new_cards_per_day"] == 7
    assert next(app.dirs.workspaces.glob(".trash/*/dbg-001-adder/src/add.py")).read_text() == "changed"
    assert content.list_items(app, "chapter") == [] and chapters.get_chapter(app, CH1).id == CH1   # index rebuilds
    assert app.conn.execute("PRAGMA journal_mode").fetchone()[0] == "wal"
    # the safety backup brings the replaced state back
    backup.restore_backup(app, backup.find_backup(app, result["safety_backup"]), confirm=True)
    assert {p["name"] for p in projects.list_projects(app)} == {"P", "later"}


def test_damaged_and_hostile_archives_are_refused(app, tmp_path):
    populate(app)
    made = backup.create_backup(app)
    data = open(made["path"], "rb").read()
    broken = tmp_path / "broken.tar.gz"
    broken.write_bytes(data[: len(data) // 2])
    assert not backup.verify_backup(broken)["ok"]
    evil = tmp_path / "evil.tar.gz"
    with tarfile.open(evil, "w:gz") as tar:
        tar.add(__file__, "workspaces/../../escape.py")
    assert "unsafe" in backup.verify_backup(evil)["problem"]
    before = tables(app)
    for path in (broken, evil):
        with pytest.raises(ContentError):
            backup.restore_backup(app, path, confirm=True)
    assert tables(app) == before and not (tmp_path / "escape.py").exists()


def test_rotation(app):
    entries = [{"name": f"{m}-{d}", "created_at": f"2027-{m:02d}-{d:02d}T00:00:00Z"} for m in (4, 3, 2, 1) for d in (20, 10)]
    doomed = [b["name"] for b in backup.rotation_plan(entries, keep_last=3, keep_monthly=3)]
    assert doomed == ["3-10", "2-10", "1-20", "1-10"]
    assert len(backup.rotation_plan(entries, 0, 0)) == len(entries) - 1
    names = [backup.create_backup(app)["name"] for _ in range(3)]
    assert [b["name"] for b in backup.list_backups(app)] == names[::-1]
    assert backup.prune(app, 1, 0, dry_run=True) == names[1::-1] and len(backup.list_backups(app)) == 3
    backup.prune(app, 1, 0)
    assert [b["name"] for b in backup.list_backups(app)] == [names[2]]


def test_report(app):
    populate(app)
    text = export.progress_report(app)
    assert "NOT verified" in text and "| 1 | C programming | 3 | 2 | 1 | 0 |" in text
