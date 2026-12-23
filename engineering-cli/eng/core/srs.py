"""Spaced repetition: the SM-2 algorithm and the review queue built on it.

The algorithm (P. A. Wozniak, "SuperMemo 2", 1990) as implemented here
--------------------------------------------------------------------
Each card carries ``EF`` (ease factor, starts at 2.5, never below 1.3), ``n`` (number of
consecutive successful recalls), ``I`` (current interval in days) and a lapse counter.
After a review graded ``q`` (0-5; 3 or more means "recalled"):

* ``q < 3`` (failed): ``n := 0``, ``I := 1``, ``EF`` unchanged. If the card had been recalled
  before (``n > 0``) the lapse counter increases.
* ``q >= 3`` (recalled):
  ``EF := max(1.3, EF + 0.1 - (5 - q) * (0.08 + (5 - q) * 0.02))``, then
  ``I := 1`` if ``n == 0``; ``I := 6`` if ``n == 1``; otherwise ``I := ceil(I * EF)`` using the
  *updated* ``EF``; finally ``n := n + 1``.

The card is next due ``I`` days after the review day. Fractional intervals are rounded up, as
the original description specifies. Cards graded below 4 are shown again later in the same
session until they reach 4 or more; those repeats are practice and do **not** change the
schedule (only the first grade of a session is recorded).

Grade words accepted by the CLI map to: again = 1, hard = 3, good = 4, easy = 5.

Everything above the "database" line is pure and unit-tested against hand-computed sequences.
"""
from __future__ import annotations

import math
from dataclasses import dataclass
from datetime import date, timedelta
from typing import Any

from . import activity, content, db
from .app import App
from .errors import NotFoundError

INITIAL_EASE = 2.5
MIN_EASE = 1.3
PASS_GRADE = 3          # q >= 3 counts as recalled
RELEARN_BELOW = 4       # in-session repetition threshold of the original algorithm
MATURE_INTERVAL = 21    # days; the usual "mature card" convention, used for statistics only
#: A card counts as *retained* (mastery evidence) once it has survived the 6-day step:
#: three consecutive recalls and a current interval of at least a week.
RETAINED_REPETITIONS = 3
RETAINED_INTERVAL = 7
GRADE_WORDS = {"again": 1, "hard": 3, "good": 4, "easy": 5}


@dataclass(frozen=True)
class CardState:
    """Scheduling state of one card. A never-reviewed card is ``CardState()``."""

    ease: float = INITIAL_EASE
    interval: int = 0
    repetitions: int = 0
    lapses: int = 0


def next_ease(ease: float, grade: int) -> float:
    """The SM-2 ease-factor update for a successful recall (clamped at :data:`MIN_EASE`)."""
    distance = 5 - grade
    return max(MIN_EASE, ease + 0.1 - distance * (0.08 + distance * 0.02))


def sm2(state: CardState, grade: int) -> CardState:
    """Apply one review. Pure: returns the new state, never mutates."""
    if isinstance(grade, bool) or not isinstance(grade, int) or not 0 <= grade <= 5:
        raise ValueError(f"grade must be an integer from 0 to 5, got {grade!r}")
    if grade < PASS_GRADE:
        return CardState(ease=state.ease, interval=1, repetitions=0,
                         lapses=state.lapses + (1 if state.repetitions > 0 else 0))
    ease = next_ease(state.ease, grade)
    if state.repetitions == 0:
        interval = 1
    elif state.repetitions == 1:
        interval = 6
    else:
        # round() first so that binary noise (6 * 2.5 = 15.000000000000002) cannot add a day
        interval = math.ceil(round(state.interval * ease, 6))
    return CardState(ease=ease, interval=interval, repetitions=state.repetitions + 1, lapses=state.lapses)


def due_date(review_day: date, interval: int) -> date:
    return review_day + timedelta(days=interval)


def parse_grade(text: str) -> int:
    """``"4"``, ``"good"``, ``"g"`` … -> 0..5. Raises ``ValueError`` with the accepted forms."""
    word = text.strip().lower()
    if word.isdigit() and 0 <= int(word) <= 5:
        return int(word)
    for name, grade in GRADE_WORDS.items():
        if word and (word == name or word == name[0]):
            return grade
    raise ValueError("grade with 0-5, or again / hard / good / easy (a/h/g/e)")


def is_retained(repetitions: int, interval_days: int) -> bool:
    return repetitions >= RETAINED_REPETITIONS and interval_days >= RETAINED_INTERVAL


# =========================================================================== database
@dataclass(frozen=True)
class SessionCard:
    """A card queued for review, with its text."""

    deck_id: str
    card_id: str
    front: str
    back: str
    is_new: bool
    due: str | None

    def to_dict(self) -> dict[str, Any]:
        return {"deck_id": self.deck_id, "card_id": self.card_id, "front": self.front,
                "back": self.back, "is_new": self.is_new, "due": self.due}


@dataclass(frozen=True)
class ReviewQueue:
    cards: list[SessionCard]
    due_total: int          # due cards before the daily limit was applied
    new_available: int      # unseen cards in the active decks before the limit
    reviews_left_today: int
    new_left_today: int
    active_decks: list[str]


def find_deck(app: App, ref: str) -> str:
    """Deck id for a deck id, a chapter id/shorthand (``4.04``) or a unique fragment of either."""
    content.ensure_index(app)
    exact = content.get_item(app, ref)
    if exact is not None and exact.kind == "deck":
        return exact.id
    try:
        chapter = content.resolve(app, ref, "chapter")
    except NotFoundError:
        return content.resolve(app, ref, "deck").id
    deck_id = chapter.data.get("deck_id")
    if not deck_id:
        raise NotFoundError(f"Chapter {chapter.id} has no flashcards.yaml yet.")
    return str(deck_id)


def active_decks(app: App, deck_id: str | None = None, all_decks: bool = False) -> list[str]:
    """Decks that new cards may be drawn from.

    By default only decks of chapters the learner has started (reading status ``reading`` or
    ``read``): introducing cards for material never read teaches recognition of sentences,
    not the subject. ``deck_id`` selects one deck explicitly; ``all_decks`` lifts the rule.
    """
    content.ensure_index(app)
    decks = content.list_items(app, kind="deck")
    if deck_id is not None:
        if not any(d.id == deck_id for d in decks):
            raise NotFoundError(f"No flashcard deck with id '{deck_id}'. See 'eng review --stats' for deck ids.")
        return [deck_id]
    if all_decks:
        return [d.id for d in decks]
    started = {r["chapter_id"] for r in app.conn.execute(
        "SELECT chapter_id FROM chapter_progress WHERE status IN ('reading','read')")}
    return [d.id for d in decks if d.source in started]


def _card_state(row: Any) -> CardState:
    return CardState(ease=row["ease"], interval=row["interval_days"], repetitions=row["repetitions"],
                     lapses=row["lapses"])


def get_state(app: App, deck_id: str, card_id: str) -> CardState | None:
    """Stored schedule of a card, or ``None`` if it was never reviewed."""
    row = app.conn.execute("SELECT * FROM srs_cards WHERE deck_id = ? AND card_id = ?",
                           (deck_id, card_id)).fetchone()
    return _card_state(row) if row else None


def reviews_done_today(app: App) -> tuple[int, int]:
    """``(scheduled reviews, new cards introduced)`` recorded today."""
    today = app.today_iso()
    reviews = db.scalar(app.conn, "SELECT COUNT(*) FROM srs_reviews WHERE day = ? AND was_new = 0", (today,), 0)
    new = db.scalar(app.conn, "SELECT COUNT(*) FROM srs_reviews WHERE day = ? AND was_new = 1", (today,), 0)
    return int(reviews), int(new)


def due_cards(app: App, deck_id: str | None = None) -> list[SessionCard]:
    """Cards whose due day is today or earlier, most overdue first. Cards whose text is no
    longer in the content are skipped (their history is kept)."""
    content.ensure_index(app)
    sql = "SELECT deck_id, card_id, due FROM srs_cards WHERE suspended = 0 AND due <= ?"
    params: list[Any] = [app.today_iso()]
    if deck_id:
        sql += " AND deck_id = ?"
        params.append(deck_id)
    cards = []
    for row in app.conn.execute(sql + " ORDER BY due, deck_id, card_id", params).fetchall():
        card = content.get_card(app, row["deck_id"], row["card_id"])
        if card:
            cards.append(SessionCard(row["deck_id"], row["card_id"], card["front"], card["back"], False, row["due"]))
    return cards


def new_cards(app: App, deck_ids: list[str]) -> list[SessionCard]:
    """Never-reviewed cards of the given decks, in deck then file order."""
    cards = []
    for deck in deck_ids:
        seen = {r["card_id"] for r in app.conn.execute("SELECT card_id FROM srs_cards WHERE deck_id = ?", (deck,))}
        for card in content.deck_cards(app, deck):
            if card["card_id"] not in seen:
                cards.append(SessionCard(deck, card["card_id"], card["front"], card["back"], True, None))
    return cards


def build_queue(app: App, deck_id: str | None = None, all_decks: bool = False,
                new_limit: int | None = None, review_limit: int | None = None) -> ReviewQueue:
    """Today's review queue: due cards first, then new cards, both capped by the daily limits
    (``new_cards_per_day`` / ``reviews_per_day`` minus what was already done today).
    Explicit ``new_limit`` / ``review_limit`` replace the remaining daily allowance."""
    reviews_done, new_done = reviews_done_today(app)
    reviews_left = max(0, app.int_setting("reviews_per_day") - reviews_done) if review_limit is None else max(0, review_limit)
    new_left = max(0, app.int_setting("new_cards_per_day") - new_done) if new_limit is None else max(0, new_limit)
    decks = active_decks(app, deck_id, all_decks)
    due = due_cards(app, deck_id)
    fresh = new_cards(app, decks)
    return ReviewQueue(cards=due[:reviews_left] + fresh[:new_left], due_total=len(due),
                       new_available=len(fresh), reviews_left_today=reviews_left,
                       new_left_today=new_left, active_decks=decks)


def record_review(app: App, deck_id: str, card_id: str, grade: int) -> dict[str, Any]:
    """Grade a card: update its schedule, append to the review history, log the event.

    Returns the new schedule (``ease``, ``interval_days``, ``repetitions``, ``lapses``, ``due``).
    """
    deck = content.get_item(app, deck_id)
    with db.transaction(app.conn) as conn:
        row = conn.execute("SELECT * FROM srs_cards WHERE deck_id = ? AND card_id = ?",
                           (deck_id, card_id)).fetchone()
        before = _card_state(row) if row else CardState()
        after = sm2(before, grade)
        today = app.today()
        due = due_date(today, after.interval).isoformat()
        values = {"ease": after.ease, "interval_days": after.interval, "repetitions": after.repetitions,
                  "lapses": after.lapses, "due": due, "last_reviewed_day": today.isoformat(),
                  "last_grade": grade}
        if row:
            db.update(conn, "srs_cards", values, "deck_id = ? AND card_id = ?", (deck_id, card_id))
        else:
            db.insert(conn, "srs_cards", {"deck_id": deck_id, "card_id": card_id,
                                          "source_id": deck.source if deck else None,
                                          "introduced_day": today.isoformat(), **values})
        db.insert(conn, "srs_reviews", {
            "deck_id": deck_id, "card_id": card_id, "ts": app.now_iso(), "day": today.isoformat(),
            "grade": grade, "was_new": 0 if row else 1, "prev_interval": before.interval,
            "new_interval": after.interval, "prev_ease": before.ease, "new_ease": after.ease})
        activity.log_event(app, "review", f"{deck_id}#{card_id}", {"grade": grade, "interval": after.interval})
    return {"deck_id": deck_id, "card_id": card_id, "grade": grade, **values}


def summary(app: App) -> dict[str, Any]:
    """Numbers for the dashboard: what is due, what was done today, how recall is going."""
    today = app.today_iso()
    reviews_done, new_done = reviews_done_today(app)
    window = (app.today() - timedelta(days=30)).isoformat()
    graded = db.scalar(app.conn, "SELECT COUNT(*) FROM srs_reviews WHERE was_new = 0 AND day >= ?", (window,), 0)
    recalled = db.scalar(app.conn, "SELECT COUNT(*) FROM srs_reviews WHERE was_new = 0 AND day >= ? AND grade >= ?",
                         (window, PASS_GRADE), 0)
    fresh = len(new_cards(app, active_decks(app))) if app.root is not None else 0
    return {
        "due_today": db.scalar(app.conn, "SELECT COUNT(*) FROM srs_cards WHERE suspended = 0 AND due <= ?", (today,), 0),
        "new_available": fresh,
        "cards_introduced": db.scalar(app.conn, "SELECT COUNT(*) FROM srs_cards", default=0),
        "mature": db.scalar(app.conn, "SELECT COUNT(*) FROM srs_cards WHERE interval_days >= ?", (MATURE_INTERVAL,), 0),
        "reviews_today": reviews_done, "new_today": new_done,
        "new_cards_per_day": app.int_setting("new_cards_per_day"),
        "reviews_per_day": app.int_setting("reviews_per_day"),
        "retention_30d": round(100.0 * recalled / graded, 1) if graded else None,
        "retention_30d_reviews": graded,
    }


def forecast(app: App, days: int = 7) -> list[dict[str, Any]]:
    """Cards coming due per day for the next ``days`` days (today includes everything overdue)."""
    today = app.today()
    result = []
    for offset in range(days):
        day = (today + timedelta(days=offset)).isoformat()
        op = "<=" if offset == 0 else "="
        n = db.scalar(app.conn, f"SELECT COUNT(*) FROM srs_cards WHERE suspended = 0 AND due {op} ?", (day,), 0)
        result.append({"day": day, "due": n})
    return result


def deck_stats(app: App) -> list[dict[str, Any]]:
    """Per-deck statistics: size, introduced, due, mature, retained, lapses, mean ease."""
    content.ensure_index(app)
    today = app.today_iso()
    stats = []
    for deck in content.list_items(app, kind="deck"):
        total = int(deck.data.get("n_cards") or 0)
        row = app.conn.execute(
            "SELECT COUNT(*) AS introduced, COALESCE(SUM(due <= ? AND suspended = 0), 0) AS due, "
            "COALESCE(SUM(interval_days >= ?), 0) AS mature, "
            "COALESCE(SUM(repetitions >= ? AND interval_days >= ?), 0) AS retained, "
            "COALESCE(SUM(lapses), 0) AS lapses, AVG(ease) AS ease FROM srs_cards WHERE deck_id = ?",
            (today, MATURE_INTERVAL, RETAINED_REPETITIONS, RETAINED_INTERVAL, deck.id)).fetchone()
        stats.append({
            "deck_id": deck.id, "title": deck.title, "source": deck.source, "cards": total,
            "introduced": row["introduced"], "new": max(0, total - row["introduced"]), "due": row["due"],
            "mature": row["mature"], "retained": row["retained"], "lapses": row["lapses"],
            "mean_ease": round(row["ease"], 2) if row["ease"] is not None else None,
        })
    return stats


def chapter_stats(app: App) -> list[dict[str, Any]]:
    """Deck statistics aggregated per source chapter (decks without a source are omitted)."""
    by_chapter: dict[str, dict[str, Any]] = {}
    for deck in deck_stats(app):
        if not deck["source"]:
            continue
        entry = by_chapter.setdefault(deck["source"], {"chapter_id": deck["source"], "decks": 0, "cards": 0,
                                                       "introduced": 0, "new": 0, "due": 0, "mature": 0,
                                                       "retained": 0, "lapses": 0})
        entry["decks"] += 1
        for key in ("cards", "introduced", "new", "due", "mature", "retained", "lapses"):
            entry[key] += deck[key]
    return list(by_chapter.values())
