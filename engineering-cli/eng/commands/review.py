"""``eng review`` - a flashcard session scheduled by SM-2."""
from __future__ import annotations

from collections import deque

from eng.core import srs
from eng.ui import Context, EndOfInput


def register(subparsers) -> None:
    p = subparsers.add_parser(
        "review", help="flashcard review session (spaced repetition)",
        description="Shows due cards, then new cards from chapters you have started. Recall the answer, press Enter, "
                    "then grade yourself: 0-5 or again/hard/good/easy (a/h/g/e). Cards graded below 4 come back in the "
                    "same session until they reach 4; only the first grade changes the schedule. ':q' stops.")
    p.add_argument("--deck", help="only this deck (deck id, chapter id or number such as 4.04)")
    p.add_argument("--all-decks", action="store_true", help="also introduce new cards from chapters not started yet")
    p.add_argument("--new", type=int, metavar="N", help="introduce at most N new cards (default: what is left of the daily limit)")
    p.add_argument("--limit", type=int, metavar="N", help="review at most N due cards (default: what is left of the daily limit)")
    p.add_argument("--stats", action="store_true", help="show statistics per deck and the coming week instead")
    p.add_argument("--json", action="store_true", help="machine-readable output (the dialogue goes to stderr)")
    p.set_defaults(func=run)


def _stats(args, ctx: Context) -> int:
    summary, decks, forecast = srs.summary(ctx.app), srs.deck_stats(ctx.app), srs.forecast(ctx.app)
    if args.deck:
        wanted = srs.find_deck(ctx.app, args.deck)
        decks = [d for d in decks if d["deck_id"] == wanted]
    if args.json:
        ctx.emit_json({"summary": summary, "decks": decks, "chapters": srs.chapter_stats(ctx.app), "forecast": forecast})
        return 0
    ctx.heading(f"Due today: {summary['due_today']}   introduced: {summary['cards_introduced']}   mature: {summary['mature']}")
    if summary["retention_30d"] is not None:
        ctx.print(f"Recall over the last 30 days: {summary['retention_30d']} % of {summary['retention_30d_reviews']} reviews")
    ctx.print("Coming up: " + "  ".join(f"{f['day'][5:]}: {f['due']}" for f in forecast))
    ctx.table([(d["deck_id"], d["cards"], d["introduced"], d["due"], d["retained"], d["mature"], d["lapses"]) for d in decks],
              ("deck", "cards", "seen", "due", "retained", "mature", "lapses"))
    return 0


def run(args, ctx: Context) -> int:
    if args.stats:
        return _stats(args, ctx)
    app = ctx.app
    deck = srs.find_deck(app, args.deck) if args.deck else None
    plan = srs.build_queue(app, deck, args.all_decks, args.new, args.limit)
    results = []
    if not plan.cards:
        if not plan.active_decks:
            ctx.print("Nothing due, and no chapter with flashcards is started yet. Mark one (eng learn mark CHAPTER "
                      "reading) or use --deck / --all-decks.")
        elif plan.due_total or plan.new_available:
            ctx.print("The daily limits are reached. Use --limit N / --new N to continue anyway.")
        else:
            ctx.print("Nothing due. Well done.")
    pending = deque((card, True) for card in plan.cards)
    total, stopped = len(plan.cards), False
    while pending and not stopped:
        card, first = pending.popleft()
        ctx.print()
        label = f"{len(results) + 1}/{total}{' new' if card.is_new else ''}" if first else "again"
        ctx.print(f"[{label}] {card.deck_id}", "dim")
        ctx.print(card.front, "bold")
        try:
            if ctx.ask("(Enter shows the answer) ") == ":q":
                break
            ctx.print(card.back)
            grade = ctx.ask_valid("Grade 0-5 or a/h/g/e: ", lambda raw: None if raw == ":q" else srs.parse_grade(raw))
        except EndOfInput:
            break
        if grade is None:
            break
        if first:      # repeats inside a session are practice and never touch the schedule
            result = srs.record_review(app, card.deck_id, card.card_id, grade)
            results.append(result)
            ctx.print(f"  next review {result['due']} (in {result['interval_days']} day(s))", "dim")
        if grade < srs.RELEARN_BELOW:
            pending.append((card, False))
    recalled = sum(r["grade"] >= srs.PASS_GRADE for r in results)
    if args.json:
        ctx.emit_json({"reviewed": results, "recalled": recalled, "remaining": total - len(results)})
    if results:
        ctx.print()
        ctx.heading(f"Reviewed {len(results)} card(s), recalled {recalled}. {total - len(results)} left in today's queue.")
    return 0
