"""``eng quiz`` - take a chapter quiz in the terminal."""
from __future__ import annotations

import random
from typing import Any

from eng.core import grading, quiz
from eng.ui import Context, EndOfInput

_HINT = {"mcq": "letter", "multi": "all correct letters, e.g. a c", "truefalse": "t/f", "short": "text", "numeric": "number"}
_QUIT, _SKIP = object(), object()


def register(subparsers) -> None:
    p = subparsers.add_parser(
        "quiz", help="take a chapter quiz",
        description="Answers are explained after each question and the attempt is recorded. Type '?' to skip a question "
                    "(counts as wrong) and ':q' to stop early (what you answered is recorded as practice). Only a "
                    "complete run of the whole quiz can pass it.")
    p.add_argument("quiz", metavar="ID", help="quiz id, chapter id or chapter number such as 4.04")
    p.add_argument("-n", "--count", type=int, help="ask at most this many questions")
    p.add_argument("--shuffle", action="store_true", help="random order (the seed is printed)")
    p.add_argument("--seed", type=int, help="reproducible shuffled order")
    p.add_argument("--retry-wrong", action="store_true", help="only questions whose latest answer was wrong")
    p.add_argument("--history", action="store_true", help="show recorded attempts instead of taking the quiz")
    p.add_argument("--json", action="store_true", help="print the result as JSON (the dialogue goes to stderr)")
    p.set_defaults(func=run)


def _ask(ctx: Context, question: dict[str, Any]) -> Any:
    def parse(raw: str) -> Any:
        if raw == ":q":
            return _QUIT
        if raw == "?":
            return _SKIP
        return grading.parse_answer(question, raw)

    return ctx.ask_valid(f"Your answer ({_HINT[question['type']]}): ", parse)


def _history(ctx: Context, loaded: quiz.Quiz, as_json: bool) -> int:
    rows = quiz.attempts(ctx.app, quiz_id=loaded.id)
    if as_json:
        ctx.emit_json(rows)
        return 0
    ctx.heading(loaded.title)
    ctx.table([(r["finished_at"], r["mode"], f"{r['correct']}/{r['total']}", f"{r['score_pct']:.0f} %",
                "passed" if r["passed"] else "") for r in rows])
    if not rows:
        ctx.print("  No attempts yet.")
    return 0


def run(args, ctx: Context) -> int:
    app = ctx.app
    loaded = quiz.load_quiz(app, args.quiz)
    if args.history:
        return _history(ctx, loaded, args.json)
    for problem in loaded.problems:
        ctx.warn(f"{loaded.path}: {problem} (question skipped)")
    seed = args.seed
    if seed is None and args.shuffle:
        seed = random.SystemRandom().randrange(1_000_000)
    wrong = quiz.wrong_question_ids(app, loaded.id) if args.retry_wrong else None
    questions = quiz.select_questions(loaded, args.count, seed, wrong)
    if not questions:
        if args.json:
            ctx.emit_json(None)
        ctx.print("No wrong answers to retry." if args.retry_wrong else "No questions selected.")
        return 0
    ctx.heading(f"{loaded.title} - {len(questions)} question(s)")
    if seed is not None:
        ctx.print(f"Order seed: {seed}", "dim")
    started_at, answers, seen = app.now_iso(), {}, []
    stopped = False
    for number, question in enumerate(questions, start=1):
        ctx.print()
        ctx.heading(f"Question {number}/{len(questions)}")
        ctx.print(str(question["prompt"]).rstrip())
        for index, choice in enumerate(question.get("choices") or [] if question["type"] in ("mcq", "multi") else []):
            ctx.print(f"  {chr(ord('a') + index)}) {str(choice).rstrip()}")
        try:
            given = _ask(ctx, question)
        except EndOfInput:
            given = _QUIT
        if given is _QUIT:
            stopped = True
            break
        seen.append(question)
        answers[question["id"]] = None if given is _SKIP else given
        if given is not _SKIP and grading.grade_answer(question, given):
            ctx.print("Correct.", "green")
        else:
            ctx.print(f"{'Skipped' if given is _SKIP else 'Wrong'}. Answer: {grading.format_correct_answer(question)}", "red")
        if question.get("explanation"):
            ctx.print(str(question["explanation"]).rstrip())
    if not seen:
        ctx.print("Stopped before the first answer; nothing recorded.")
        return 1
    # Stopping early records only what was presented and answered, always as practice.
    mode = "retry-wrong" if args.retry_wrong else ("subset" if stopped else "full")
    result = quiz.record_attempt(app, loaded, seen, answers, mode, seed, started_at)
    if args.json:
        ctx.emit_json(result.to_dict())
    ctx.print()
    ctx.heading(f"Score: {result.correct}/{result.total} ({result.score_pct:.0f} %)")
    if result.passed:
        ctx.print("Quiz passed.", "green")
    elif not result.complete:
        ctx.print("Recorded as practice: only a complete run of the whole quiz can pass it.")
    else:
        ctx.print(f"Not passed (needs {quiz.pass_mark(app):.0f} %).", "yellow")
    if result.correct < result.total:
        ctx.print(f"Retry the wrong ones: eng quiz {args.quiz} --retry-wrong", "cyan")
    return 0
