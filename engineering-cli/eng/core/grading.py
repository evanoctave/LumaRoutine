"""Pure question validation, answer parsing and grading (CONVENTIONS section 5).

No I/O and no database: these functions decide what "correct" means, so they are kept small,
deterministic and exhaustively unit-tested. Both the indexer (to reject malformed questions)
and the quiz engine (to grade) use them, which guarantees a question that indexes is gradable.

Grading rules:

========== ================================================================================
mcq        the chosen 0-based index equals ``answer``
multi      the *set* of chosen indices equals the set in ``answer`` (order and duplicates
           are irrelevant; a subset or superset is wrong - no partial credit)
truefalse  the boolean equals ``answer``
short      after normalisation (Unicode NFKC, case-folded, surrounding whitespace removed,
           inner whitespace runs collapsed to one space) the text equals one accepted answer
numeric    ``abs(given - answer) <= tolerance`` (absolute; default tolerance 0, in which case
           values within 1e-9 relative are accepted so 0.1+0.2 still matches 0.3)
========== ================================================================================
"""
from __future__ import annotations

import math
import re
import unicodedata
from typing import Any, Mapping

QUESTION_TYPES = ("mcq", "multi", "truefalse", "short", "numeric")

_TRUE_WORDS = {"t", "true", "y", "yes", "1"}
_FALSE_WORDS = {"f", "false", "n", "no", "0"}


class AnswerFormatError(ValueError):
    """The learner's raw input cannot be interpreted for this question type.

    Not a wrong answer: the interactive quiz re-prompts instead of grading.
    """


def _is_int(value: Any) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _is_number(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def question_problem(question: Any) -> str | None:
    """Return why a question from ``quiz.yaml`` is unusable, or ``None`` when it is valid."""
    if not isinstance(question, Mapping):
        return "must be a mapping"
    if not isinstance(question.get("id"), str) or not question["id"].strip():
        return "missing string 'id'"
    if not isinstance(question.get("prompt"), str) or not question["prompt"].strip():
        return "missing 'prompt'"
    qtype = question.get("type")
    if qtype not in QUESTION_TYPES:
        return f"type {qtype!r} is not one of {', '.join(QUESTION_TYPES)}"
    if "answer" not in question or question["answer"] is None:
        return "missing 'answer'"
    answer = question["answer"]
    if qtype in ("mcq", "multi"):
        choices = question.get("choices")
        if not isinstance(choices, list) or len(choices) < 2:
            return "needs a 'choices' list with at least 2 entries"
        if qtype == "mcq":
            if not _is_int(answer) or not 0 <= answer < len(choices):
                return "mcq 'answer' must be a valid 0-based index into 'choices'"
        elif not (isinstance(answer, list) and answer
                  and all(_is_int(a) and 0 <= a < len(choices) for a in answer)):
            return "multi 'answer' must be a non-empty list of valid 0-based indices"
    elif qtype == "truefalse":
        if not isinstance(answer, bool):
            return "truefalse 'answer' must be true or false"
    elif qtype == "short":
        accepted = answer if isinstance(answer, list) else [answer]
        if not accepted or not all(isinstance(a, (str, int, float)) and not isinstance(a, bool)
                                   and str(a).strip() for a in accepted):
            return "short 'answer' must be a non-empty string or a list of accepted strings"
    elif qtype == "numeric":
        if not _is_number(answer):
            return "numeric 'answer' must be a finite number"
        tolerance = question.get("tolerance", 0)
        if tolerance is not None and (not _is_number(tolerance) or tolerance < 0):
            return "numeric 'tolerance' must be a non-negative number"
    return None


def normalize_text(text: Any) -> str:
    """Canonical form used to compare short answers (see the module table)."""
    folded = unicodedata.normalize("NFKC", str(text)).casefold()
    return " ".join(folded.split())


def accepted_short_answers(question: Mapping[str, Any]) -> list[str]:
    answer = question["answer"]
    return [str(a) for a in (answer if isinstance(answer, list) else [answer])]


def grade_answer(question: Mapping[str, Any], given: Any) -> bool:
    """True if ``given`` (already parsed to the natural Python type) is correct.

    ``None`` (skipped / unanswered) and values of the wrong type are simply incorrect; grading
    never raises for a valid question.
    """
    if given is None:
        return False
    qtype = question.get("type")
    answer = question.get("answer")
    if qtype == "mcq":
        return _is_int(given) and given == answer
    if qtype == "multi":
        if not isinstance(given, (list, tuple, set, frozenset)) or not all(_is_int(g) for g in given):
            return False
        return set(given) == set(answer)
    if qtype == "truefalse":
        return isinstance(given, bool) and given == answer
    if qtype == "short":
        if not isinstance(given, (str, int, float)) or isinstance(given, bool):
            return False
        wanted = {normalize_text(a) for a in accepted_short_answers(question)}
        return normalize_text(given) in wanted
    if qtype == "numeric":
        if not _is_number(given):
            return False
        tolerance = question.get("tolerance") or 0
        difference = abs(float(given) - float(answer))
        if tolerance > 0:
            # A hair of slack so that a value exactly on the boundary is not rejected by
            # binary floating point (3.35 - 3.3 is 0.05000000000000027).
            return difference <= tolerance * (1 + 1e-9) + 1e-12
        return math.isclose(float(given), float(answer), rel_tol=1e-9, abs_tol=1e-12)
    return False


def _parse_choice_token(token: str, n_choices: int) -> int:
    """One choice typed as a letter (a, b, …) or a 1-based number -> 0-based index."""
    token = token.strip().lower().rstrip(").")
    if len(token) == 1 and "a" <= token <= "z":
        index = ord(token) - ord("a")
    elif token.isdigit():
        index = int(token) - 1
    else:
        raise AnswerFormatError(f"'{token}' is not a choice; type a letter such as a")
    if not 0 <= index < n_choices:
        last = chr(ord("a") + n_choices - 1)
        raise AnswerFormatError(f"choose between a and {last}")
    return index


def parse_number(raw: str) -> float:
    """Parse decimal, scientific, hex (0x), binary (0b) or octal (0o) notation."""
    text = raw.strip().replace("_", "")
    if not text:
        raise AnswerFormatError("type a number")
    try:
        if re.fullmatch(r"[+-]?0[xXbBoO][0-9a-fA-F]+", text):
            return float(int(text, 0))
        value = float(text)
    except ValueError:
        raise AnswerFormatError(
            f"'{raw.strip()}' is not a number (no units; decimal, 1e-3 or 0x1F forms are accepted)"
        ) from None
    if not math.isfinite(value):
        raise AnswerFormatError("type a finite number")
    return value


def parse_answer(question: Mapping[str, Any], raw: str) -> Any:
    """Turn a typed line into the value :func:`grade_answer` expects.

    Raises :class:`AnswerFormatError` (with a message that states the expected format) when the
    input cannot be an answer of this type at all.
    """
    qtype = question.get("type")
    text = raw.strip()
    if not text:
        raise AnswerFormatError("empty answer")
    if qtype == "mcq":
        return _parse_choice_token(text, len(question["choices"]))
    if qtype == "multi":
        tokens = [t for t in re.split(r"[\s,;]+", text) if t]
        if len(tokens) == 1 and tokens[0].isalpha() and len(tokens[0]) > 1:
            tokens = list(tokens[0])  # "acd" typed without separators
        return sorted({_parse_choice_token(t, len(question["choices"])) for t in tokens})
    if qtype == "truefalse":
        word = text.lower()
        if word in _TRUE_WORDS:
            return True
        if word in _FALSE_WORDS:
            return False
        raise AnswerFormatError("answer true or false (t/f)")
    if qtype == "numeric":
        return parse_number(text)
    return text


def format_correct_answer(question: Mapping[str, Any]) -> str:
    """Human-readable correct answer, shown after the learner has answered."""
    qtype = question.get("type")
    answer = question.get("answer")
    choices = question.get("choices") or []

    def label(index: int) -> str:
        text = " ".join(str(choices[index]).split()) if 0 <= index < len(choices) else "?"
        return f"{chr(ord('a') + index)}) {text}"

    if qtype == "mcq":
        return label(answer)
    if qtype == "multi":
        return "; ".join(label(i) for i in sorted(set(answer)))
    if qtype == "truefalse":
        return "true" if answer else "false"
    if qtype == "short":
        return " | ".join(accepted_short_answers(question))
    if qtype == "numeric":
        tolerance = question.get("tolerance") or 0
        return f"{answer} (± {tolerance})" if tolerance else str(answer)
    return str(answer)
