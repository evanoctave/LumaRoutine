---
id: engineering-cli-readme
title: engineering-cli
type: doc
domain: meta
tags: [eng-cli, tooling]
updated: 2026-12-23
---

# engineering-cli

## Purpose

The `eng` command and `eng.core`, the library behind it. They turn this repository's Markdown and YAML into a
training system: read chapters, take quizzes, review flashcards on a schedule, work on challenges and labs, and see
what your results say about what to do next. Everything runs offline.

## What is here

| Path | Contents |
|---|---|
| `eng/core/` | content index, search, SM-2, grading, workspaces, assessments, mastery, projects, career, export, backup |
| `eng/commands/` | one module per sub-command, discovered automatically |
| `eng/cli.py`, `eng/ui.py` | entry point (documents how to add a command); terminal input/output |
| `tests/` | pytest suite; uses its own small content tree, never the real one |
| `docs/ARCHITECTURE.md` | structure, decisions, environment variables, settings |
| `docs/DATA_MODEL.md` | every table and column, and the exact mastery rules |
| `docs/CORE_API.md` | the stable interface for the web app and new commands |
| `tools/gen_core_api.py` | regenerates the reference part of `CORE_API.md` |

## Prerequisites

Python 3.10 or newer and PyYAML. Tests need pytest. Challenges and labs need whatever their manifest lists (usually a C
compiler and make).

## How to use it

Install, from the repository root (use a virtual environment if your system Python is externally managed):

```bash
python3 -m pip install -e engineering-cli
```

Without installing: `PYTHONPATH=engineering-cli python3 -m eng status`.

```bash
eng status                      # what is due, how you are doing, what to do next
eng learn                       # all chapters; also: learn show 1.01, learn next, learn mark 1.01 read
eng quiz 1.01                   # take the quiz; --retry-wrong, --shuffle, -n 5, --history
eng review                      # today's flashcards; --deck 1.01, --stats
eng challenge list --status new # also: show, start, test, hint, solution, giveup, reset, status
eng lab list                    # also: show, start, test, solution, giveup, reset, done
eng search "clock enable" --kind note
eng index                       # content problems; --strict for a non-zero exit code
```

A chapter is named by id, by number (`4.04`) or by a unique part of its id. Commands that output data accept `--json`.
Exit codes: 0 success, 1 failed, 2 wrong usage or unknown id, 3 environment problem, 130 interrupted.

Your data is in `~/.engineering-os/` (`$ENGOS_HOME`): `engos.db`, `workspaces/`, `backups/`, `config.json`. The repository
is never modified by the program. Exception to keep in mind: a lab workspace contains *links* to `reusable-libraries/` and
`third_party/`; editing a file through them edits the repository.

What counts as progress: quizzes passed in one complete run, cards recalled over time, tests that pass with unmodified
test files, completed labs, and assessments passed in time. Marking a chapter as read is only a bookmark.

## How it connects to the rest of Engineering OS

It reads every content directory through the contracts in `docs/CONVENTIONS.md`. `training-platform/` (the web app) uses
`eng.core` and the same database, so the terminal and the browser show the same state.

Run the tests:

```bash
cd engineering-cli && python3 -m pytest -q
```

## Status

**Verified** on 2026-12-23, Linux x86-64, Python 3.13:

- `python3 -m pytest -q`: 138 passed.
- `eng index` and `eng status` on the real, partly written repository, without a crash and with 0 content errors.
- One real C++ challenge (`dbg-023`): failed untouched, solution locked, passed after applying the reference solution.
- The 8 chapter labs that had starter files at the time: `eng lab test` failed untouched and passed with the reference
  solution, from a workspace outside the repository.
- All files compile with Python 3.11, and `eng status` was run with it.

**Not verified:** Python 3.10, macOS, `pip install` and the installed `eng` script (the program was run as `python3 -m eng`), the
pager on an interactive terminal, physical hardware.

**Not implemented** (the core functions exist and are tested; there is no command yet): projects, career, assessments, interview
practice, backup, export/import, progress report. Project templates are indexed but cannot be instantiated. Nothing
suspends a flashcard, and backups are not made automatically.

**Known limitations**

- Tests and challenge code run with your user permissions: process isolation and a timeout, not a sandbox.
- Test files changed in a workspace are detected for challenges that declare them read-only. Labs declare none, so an edited
  lab test is not noticed.
- Links to notes that are not written yet appear as warnings in `eng index`.
