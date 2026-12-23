"""``eng learn`` - textbook navigation and reading status."""
from __future__ import annotations

from eng.core import chapters, content, mastery
from eng.core.errors import NotFoundError
from eng.ui import Context

_MARK = {"read": "x", "reading": ">", "unread": " ", "unwritten": "-"}


def register(subparsers) -> None:
    p = subparsers.add_parser("learn", help="list, read and mark textbook chapters",
                              description="CHAPTER is an id, a number such as 4.04, or a unique part of an id. "
                                          "Without an action, lists all parts.")
    p.set_defaults(func=run_list, part=None, json=False)
    actions = p.add_subparsers(dest="action", metavar="ACTION")

    a = actions.add_parser("list", help="parts and chapters with reading status and mastery level")
    a.add_argument("--part", type=int, help="only this part number")
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_list)

    a = actions.add_parser("show", help="read a chapter in the pager (marks an unread chapter as 'reading')")
    a.add_argument("chapter", metavar="CHAPTER")
    a.add_argument("--file", choices=("chapter", "exercises", "lab"), default="chapter", help="which file (default: chapter)")
    a.add_argument("--path", action="store_true", help="only print the absolute path (changes nothing)")
    a.set_defaults(func=run_show)

    a = actions.add_parser("next", help="suggest the next chapter")
    a.add_argument("--part", type=int, help="only consider this part")
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_next)

    a = actions.add_parser("mark", help="set the reading status (self-reported; never counts as mastery)")
    a.add_argument("chapter", metavar="CHAPTER")
    a.add_argument("status", choices=chapters.READING_STATUSES)
    a.set_defaults(func=run_mark)

    a = actions.add_parser("exercises", help="exercise checklist of a chapter")
    a.add_argument("chapter", metavar="CHAPTER")
    a.add_argument("--done", action="append", default=[], metavar="N", help="tick exercise N (repeatable)")
    a.add_argument("--undo", action="append", default=[], metavar="N", help="untick exercise N (repeatable)")
    a.add_argument("--json", action="store_true", help="machine-readable output")
    a.set_defaults(func=run_exercises)


def run_list(args, ctx: Context) -> int:
    parts = [p for p in chapters.parts_overview(ctx.app) if args.part is None or p["number"] == args.part]
    if not parts:
        raise NotFoundError(f"There is no part {args.part}." if args.part is not None else "No textbook content found.")
    levels = {m.chapter_id: m.level for m in mastery.chapter_mastery(ctx.app)}
    for part in parts:
        for chapter in part["chapters"]:
            chapter["level"] = levels.get(chapter["id"], 0)
    if args.json:
        ctx.emit_json(parts)
        return 0
    for part in parts:
        ctx.heading(f"Part {part['number']}: {part['title']}  ({part['read']} read, {part['written']} written, "
                    f"{part['planned']} planned)")
        ctx.table([(f"[{_MARK[c['status']]}]", c["label"], c["title"],
                    f"level {c['level']}" if c["written"] else "not written yet") for c in part["chapters"]])
    ctx.print("[x] read  [>] reading  [ ] unread  [-] not written yet", "dim")
    return 0


def run_show(args, ctx: Context) -> int:
    chapter = chapters.get_chapter(ctx.app, args.chapter)
    relative = {"chapter": chapter.path, "exercises": chapter.exercises_path, "lab": chapter.lab_path}[args.file]
    if relative is None:
        raise NotFoundError(f"Chapter {chapter.id} has no {args.file} file yet.")
    path = ctx.app.abspath(relative)
    if args.path:
        ctx.print(str(path))
        return 0
    if args.file == "chapter":
        text = content.read_markdown(ctx.app, chapter)
    else:
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError as exc:
            raise NotFoundError(f"Cannot read {relative}: {exc}") from exc
    if args.file == "chapter" and chapters.get_status(ctx.app, chapter.id) == "unread":
        chapters.set_status(ctx.app, chapter.id, "reading")
    ctx.page(text)
    return 0


def run_next(args, ctx: Context) -> int:
    chapter = chapters.next_chapter(ctx.app, args.part)
    if chapter is None:
        if args.json:
            ctx.emit_json(None)
        else:
            ctx.print("Every written chapter is marked read. 'eng status' suggests what to practise.")
        return 0
    status = chapters.get_status(ctx.app, chapter.id)
    if args.json:
        ctx.emit_json({**chapter.to_dict(), "label": chapter.label, "status": status})
        return 0
    ctx.print(f"{chapter.label} {chapter.title}  [{status}]", "bold")
    unread = [p for p in chapter.prerequisites if chapters.get_status(ctx.app, p) != "read"]
    if unread:
        ctx.print(f"  prerequisites not marked read: {', '.join(unread)}", "yellow")
    ctx.print(f"  eng learn show {chapter.id}", "cyan")
    return 0


def run_mark(args, ctx: Context) -> int:
    chapter = chapters.get_chapter(ctx.app, args.chapter)
    chapters.set_status(ctx.app, chapter.id, args.status)
    ctx.print(f"{chapter.label} {chapter.title}: {args.status}")
    if args.status == "read" and chapter.quiz_id:
        ctx.print(f"  Check yourself: eng quiz {chapter.id}", "cyan")
    return 0


def run_exercises(args, ctx: Context) -> int:
    chapter = chapters.get_chapter(ctx.app, args.chapter)
    for key in args.done:
        chapters.set_exercise(ctx.app, chapter, key, True)
    for key in args.undo:
        chapters.set_exercise(ctx.app, chapter, key, False)
    items = chapters.list_exercises(ctx.app, chapter)
    if args.json:
        ctx.emit_json(items)
        return 0
    ctx.heading(f"{chapter.label} {chapter.title}: exercises")
    ctx.table([(f"[{'x' if e['done'] else ' '}]", e["key"], e["title"]) for e in items])
    if not items:
        ctx.print("  No exercises.md with numbered headings yet.")
    return 0
