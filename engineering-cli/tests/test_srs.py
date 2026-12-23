from datetime import date

import pytest

from conftest import CH1
from eng.core import chapters, srs
from eng.core.errors import NotFoundError
from eng.core.srs import CardState, sm2

DECK = f"{CH1}-cards"


def run(grades):
    states, state = [], CardState()
    for grade in grades:
        state = sm2(state, grade)
        states.append((state.interval, round(state.ease, 4), state.repetitions, state.lapses))
    return states


def test_all_good():
    # q=4 leaves EF at 2.5: 1, 6, 6*2.5=15, ceil(37.5)=38, 38*2.5=95
    assert run([4] * 5) == [(1, 2.5, 1, 0), (6, 2.5, 2, 0), (15, 2.5, 3, 0), (38, 2.5, 4, 0), (95, 2.5, 5, 0)]


def test_all_easy():
    # q=5 adds 0.1 each time: third interval ceil(6*2.8)=17, fourth ceil(17*2.9)=50 (49.3)
    assert run([5] * 4) == [(1, 2.6, 1, 0), (6, 2.7, 2, 0), (17, 2.8, 3, 0), (50, 2.9, 4, 0)]


def test_hard_lapse_and_recovery():
    # q=3 subtracts 0.14: 2.36, 2.22, 2.08 -> ceil(6*2.08)=13. A lapse resets n and I, keeps EF.
    assert run([3, 3, 3, 1, 4, 4]) == [(1, 2.36, 1, 0), (6, 2.22, 2, 0), (13, 2.08, 3, 0), (1, 2.08, 0, 1),
                                       (1, 2.08, 1, 1), (6, 2.08, 2, 1)]


def test_failing_a_new_card_is_not_a_lapse_and_ease_has_a_floor():
    assert run([0, 2]) == [(1, 2.5, 0, 0), (1, 2.5, 0, 0)]
    assert run([3] * 12)[-1][1] == 1.3


@pytest.mark.parametrize("bad", [-1, 6, True, 3.0, "4"])
def test_grade_range(bad):
    with pytest.raises(ValueError):
        sm2(CardState(), bad)


def test_parse_grade():
    assert [srs.parse_grade(t) for t in ("0", "again", "H", "good", "e")] == [0, 1, 3, 4, 5]
    for bad in ("", "6", "x", "-1"):
        with pytest.raises(ValueError):
            srs.parse_grade(bad)


def test_due_date():
    assert srs.due_date(date(2028, 2, 28), 2) == date(2028, 3, 1)


def test_queue_limits_and_schedule(app, clock):
    assert srs.build_queue(app).cards == []                     # no chapter started yet
    assert srs.build_queue(app, all_decks=True).new_available == 5
    chapters.set_status(app, CH1, "reading")
    app.config["new_cards_per_day"] = 3
    queue = srs.build_queue(app)
    assert [c.card_id for c in queue.cards] == ["c01", "c02", "c03"] and queue.cards[0].is_new
    for card in queue.cards:
        srs.record_review(app, card.deck_id, card.card_id, 4)
    assert srs.build_queue(app).cards == []                     # daily allowance used up
    assert len(srs.build_queue(app, new_limit=1).cards) == 1    # explicit override
    clock.advance(days=1)
    app.config["reviews_per_day"] = 2
    queue = srs.build_queue(app)
    assert (queue.due_total, [c.is_new for c in queue.cards]) == (3, [False, False, True, True])
    srs.record_review(app, DECK, "c01", 1)
    assert srs.get_state(app, DECK, "c01") == CardState(2.5, 1, 0, 1)
    stats = srs.deck_stats(app)[0]
    assert (stats["cards"], stats["introduced"], stats["due"], stats["lapses"]) == (5, 3, 2, 1)
    assert srs.chapter_stats(app)[0]["chapter_id"] == CH1
    summary = srs.summary(app)
    assert (summary["retention_30d"], summary["retention_30d_reviews"]) == (0.0, 1)
    assert sum(f["due"] for f in srs.forecast(app)) == 3


def test_find_deck(app):
    assert srs.find_deck(app, "1.01") == srs.find_deck(app, DECK) == srs.find_deck(app, CH1) == DECK
    with pytest.raises(NotFoundError):
        srs.find_deck(app, "1.02")
