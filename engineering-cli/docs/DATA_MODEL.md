---
id: eng-cli-data-model
title: engineering-cli data model and mastery rules
type: doc
domain: meta
tags: [eng-cli, data-model]
updated: 2026-12-23
---

# Data model

One SQLite file, `$ENGOS_HOME/engos.db`. `PRAGMA user_version` is the schema version (currently 3). User
tables are created only by the numbered migrations in `eng/core/db.py`; before a migration of an existing
database a snapshot `backups/pre-migration-v<N>-<time>.sqlite3` is written.

Conventions: `*_at` and `ts` are UTC (`2027-01-10T12:00:00Z`); `day`, `due`, `*_on`, `*_date` and `date` are
local calendar days (`2027-01-10`), because "due today" and streaks are about the learner's day; booleans are
0/1; `id` is a row number unless stated otherwise. Content ids are plain text without foreign keys, so history
survives content changes.

## Migrations

| Version | Adds |
|---|---|
| 1 | meta, events, chapters, exercises, quizzes, flashcards, workspaces, test runs, labs |
| 2 | assessments, interview practice, `quiz_attempts.assessment_attempt_id` |
| 3 | projects, milestones, tasks, time log, career tables |

## User tables

### meta - small key/value facts about the database (reserved; nothing is stored yet)
| Column | Meaning |
|---|---|
| `key`, `value` | name and text value |

### events - the study log; streaks and the activity view are derived from it
| Column | Meaning |
|---|---|
| `id`, `ts`, `day` | when (the local `day` is stored so a later timezone change does not rewrite streaks) |
| `kind` | what happened: `quiz_attempt`, `review`, `test_run`, `solved`, `hint`, `gave_up`, `lab_done`, `backup`, ... |
| `ref_id` | the content or row id concerned |
| `detail` | JSON with the key facts |

Only learning actions extend a streak (`activity.STREAK_KINDS`).

### chapter_progress - where was I? (self-reported, never mastery evidence)
| Column | Meaning |
|---|---|
| `chapter_id`, `status` | `unread`, `reading` or `read` |
| `started_at`, `finished_at`, `updated_at` | first start, first finish, last change |

### exercise_progress - exercise checklist (self-reported)
| Column | Meaning |
|---|---|
| `chapter_id`, `exercise_key` | `ex03` is exercise 3 of the chapter |
| `done`, `updated_at` | ticked or not, last change |

### quiz_attempts - one row per recorded run of a quiz
| Column | Meaning |
|---|---|
| `id`, `quiz_id`, `source_id` | the quiz and the chapter/assessment it belongs to |
| `mode` | `full`, `subset`, `retry-wrong`, `assessment`; only `full`/`assessment` can pass a quiz |
| `seed` | shuffle seed, to reproduce the order |
| `started_at`, `finished_at`, `day` | when |
| `quiz_size` | questions in the quiz at that time; compared with `total` to know the run was complete |
| `total`, `answered`, `correct`, `score_pct` | presented, answered, right, `100 * correct / total` |
| `assessment_attempt_id` | the assessment attempt this was part of, else NULL |

### quiz_answers - per-question results, for "retry what I got wrong"
| Column | Meaning |
|---|---|
| `attempt_id`, `position`, `question_id` | which question, in presented order |
| `given`, `correct` | the answer as JSON (NULL = skipped) and whether it was right |

### srs_cards - current SM-2 schedule of every card seen
| Column | Meaning |
|---|---|
| `deck_id`, `card_id`, `source_id` | the card and its chapter |
| `ease`, `interval_days`, `repetitions`, `lapses` | SM-2 state |
| `due` | next review day |
| `introduced_day`, `last_reviewed_day`, `last_grade` | history needed for limits, staleness and statistics |
| `suspended` | excluded from reviews (no command sets it yet) |

SM-2: grade below 3 resets `repetitions` to 0 and the interval to 1 day and keeps the ease. Otherwise
`EF = max(1.3, EF + 0.1 - (5-q) * (0.08 + (5-q) * 0.02))`, and the interval is 1, then 6, then `ceil(interval * EF)`.

### srs_reviews - append-only review history (retention statistics; the schedule could be rebuilt from it)
| Column | Meaning |
|---|---|
| `id`, `deck_id`, `card_id`, `ts`, `day`, `grade` | the review |
| `was_new` | first ever review of the card (counts against the new-card limit) |
| `prev_interval`, `new_interval`, `prev_ease`, `new_ease` | the state change |

### work_items - challenges and labs that were started
| Column | Meaning |
|---|---|
| `item_id`, `item_kind`, `workspace` | the item, `challenge` or `lab`, and its top workspace directory |
| `status` | `started`, `solved` or `gave_up` (permanent) |
| `started_at`, `solved_at`, `gave_up_at` | when |
| `hints_revealed`, `hints_at_solve` | hints seen so far, and at the moment of solving (decides mastery) |
| `solution_viewed_at`, `reset_count` | first look at the solution; number of fresh copies made |

### test_runs - every test run
| Column | Meaning |
|---|---|
| `id`, `item_id`, `ts`, `command` | what was run |
| `exit_code`, `passed`, `timed_out`, `duration_s` | the result |
| `tampered` | a declared read-only file differed from the repository, so a pass does not count |
| `output` | last 64 KiB of combined output |

### lab_completions - the learner's own statements about labs
| Column | Meaning |
|---|---|
| `id`, `lab_id`, `ts`, `day`, `note` | which lab, when, free text |
| `physically_validated`, `statement` | the explicit yes/no and the full dated sentence it was recorded as |
| `tests_passed` | whether a counting test run existed; NULL when the lab has no automated test |

### assessment_attempts - timed attempts
| Column | Meaning |
|---|---|
| `id`, `assessment_id`, `started_at`, `deadline_at`, `finished_at` | the attempt; the deadline is fixed at the start |
| `status` | `in_progress`, `finished`, `abandoned` |
| `time_limit_minutes`, `passing_score` | copied from the manifest, so later edits do not change old results |
| `score`, `within_time`, `passed` | weighted score; passed needs both the score and the deadline |

### assessment_parts - graded parts
| Column | Meaning |
|---|---|
| `attempt_id`, `part_index`, `kind`, `weight` | the part as in the manifest |
| `score_pct`, `detail`, `graded_at` | result; `detail` is JSON and holds `self_scored: true` for rubric parts |

### interview_sessions - mock interviews
| Column | Meaning |
|---|---|
| `id`, `started_at`, `finished_at`, `status`, `time_limit_minutes` | the session |
| `spec`, `question_ids` | JSON: how it was assembled, and the ordered questions |

### interview_practice - self-graded practice (not mastery evidence)
| Column | Meaning |
|---|---|
| `id`, `question_id`, `bank_id`, `category`, `ts`, `day` | the question; category copied for statistics |
| `key_points_total`, `key_points_hit`, `hit_indexes` | which key points the learner says they covered |
| `self_grade`, `seconds`, `note`, `session_id` | optional overall grade 0-5, time, remark, mock session |

### projects
| Column | Meaning |
|---|---|
| `id`, `name`, `description` | unique name and text |
| `status` | `idea`, `active`, `paused`, `done`, `dropped` |
| `repo_path`, `repo_url` | where the code is |
| `started_on`, `target_date`, `finished_on`, `created_at`, `updated_at` | dates |

### milestones
| Column | Meaning |
|---|---|
| `id`, `project_id`, `title`, `due_date`, `position` | what, when, manual order |
| `status`, `done_on` | `open`, `done`, `dropped` |

### tasks
| Column | Meaning |
|---|---|
| `id`, `project_id`, `milestone_id`, `title`, `notes` | the task; the milestone is optional |
| `status`, `priority`, `due_date` | `todo`/`doing`/`done`/`dropped`; 1 high, 2 normal, 3 low |
| `created_at`, `done_at` | when |

### time_log - minutes worked (never mastery evidence)
| Column | Meaning |
|---|---|
| `id`, `project_id`, `task_id`, `ref_id` | on what; the entry outlives a deleted project |
| `day`, `minutes`, `note`, `ts` | when, how long, remark, when it was entered |

### applications
| Column | Meaning |
|---|---|
| `id`, `company`, `role`, `link`, `notes` | the application |
| `status` | latest dated status: `planned`, `applied`, `online-assessment`, `interview`, `offer`, `rejected`, `withdrawn` |
| `created_at`, `updated_at` | when |

### application_status_history - the dated pipeline
| Column | Meaning |
|---|---|
| `id`, `application_id`, `status`, `date`, `note` | one status change; old steps can be back-filled |

### contacts
| Column | Meaning |
|---|---|
| `id`, `name`, `company`, `role`, `link`, `notes` | the person |
| `last_contact_on`, `application_id`, `created_at` | last contact, optional related application, when entered |

### accomplishments - facts for a resume; the software never fills these in
| Column | Meaning |
|---|---|
| `id`, `date`, `title`, `situation`, `action`, `result` | the learner's own words; may be empty |
| `metric_name`, `metric_value`, `metric_unit` | NULL until the learner has a real number |
| `evidence`, `tags` | path or link; JSON list |
| `verified_by_me` | set only by the learner; cleared when a claim is edited |
| `created_at`, `updated_at` | when |

## Index tables (`idx_*`, a rebuildable cache)

Never migrated, exported or backed up. Dropped and rebuilt when `INDEX_FORMAT`, the repository path or the
search mode changes.

| Table | Holds |
|---|---|
| `idx_meta` | format, repository path, search mode, last index time |
| `idx_files` | path, mtime, size, kind, parsed records and problems per file |
| `idx_items` | one row per part, chapter, note, quiz, deck, bank, challenge, lab, assessment, template, library, doc |
| `idx_cards`, `idx_iq` | flashcards; interview questions without model answers |
| `idx_links` | references: prerequisite, next, source, skill, wikilink (backlinks are the reverse lookup) |
| `idx_problems` | content problems |
| `idx_search` | FTS5 table (or a plain table when FTS5 is missing) |

## Mastery rules

Implemented in `eng/core/mastery.py`. Levels are cumulative: a level needs every level below it.

| Level | Name | Evidence required for a chapter |
|---|---|---|
| 0 | no evidence | - |
| 1 | quiz passed | one complete run of the chapter quiz (every question presented and answered in one attempt) at or above `quiz_pass_percent` |
| 2 | retained | at least 80 % of the deck's current cards retained, **or** another complete passing run at least 21 days after the first |
| 3 | applied | two linked challenges/labs passed (one if only one is linked) |
| 4 | assessed | a certifying assessment covering the chapter's domain |

Details:

- A card is **retained** with at least 3 successive recalls and an interval of at least 7 days, and only while it is not
  overdue by more than its own interval. Neglected reviews therefore lower mastery again: nothing is known about a
  memory that has not been tested.
- **Linked** work: challenges whose `skills` name the chapter, and labs whose `prerequisites` name it (a chapter lab
  is linked to its chapter). Practical parts of assessments are excluded.
- A challenge counts when its tests passed with untouched read-only files, before giving up, and without having
  revealed every hint (the last hint is nearly the answer).
- A lab with an automated test counts only with a recorded pass. A bench lab counts through the learner's completion
  statement, but self-reported labs alone never reach level 3 when the chapter also has automatically tested work.
- A **certifying assessment** was finished before the deadline with a passing score, is not of level `diagnostic`, and
  reaches the passing score on its automatically graded parts alone. Assessments are declared per domain, so level 4
  means "this chapter's evidence is complete and the domain was examined", not that every chapter was examined.
- **Domain level**: the highest level that at least 80 % of the domain's written chapters have reached; `mean` is shown beside
  it. Unwritten chapters are not counted, so a domain's level can drop when chapters are added.
- **Never evidence**: reading status, ticked exercises, logged time, streaks, interview self-grades, partial or retry quizzes.

**Weakest areas**: chapters already worked on, ordered by level, last complete quiz score, share of retained cards, lapses.

**What to do next**: (1) due reviews, or new cards when nothing is due; (2) the chapter being read, else the first one in the
suggested order that is unread or whose quiz is not passed; (3) a started challenge, else an unsolved runnable one
for the weakest area, else the easiest unsolved one.

## Export

`export.export_data` returns `{"format": "engos-export", "schema_version", "app_version", "exported_at", "config",
"tables": {<table>: [<row>, ...]}}` with every user table. Import replaces everything in one transaction after validation and a
safety backup; an export from an older schema is accepted. Workspaces are files: they are in backups, not exports.

## Backups

`backups/engos-backup-<UTC time>[-label].tar.gz` holds `manifest.json` (schema version, SHA-256 of the database), `engos.db`
(sqlite3 backup API, without `idx_*`), `config.json` and `workspaces/` (without `.trash`). Rotation keeps the newest
`backup_keep_last` and the newest of each of the last `backup_keep_monthly` months.
