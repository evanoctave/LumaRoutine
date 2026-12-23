---
id: eng-cli-architecture
title: engineering-cli architecture
type: doc
domain: meta
tags: [eng-cli, architecture]
updated: 2026-12-23
---

# engineering-cli architecture

## Shape

```mermaid
flowchart TD
  repo[(Repository: Markdown + YAML)] -->|content_parse, content| idx[(idx_* cache)]
  cli[eng.cli + eng.commands] --> core[eng.core]
  web[engos_web] --> core
  core --> idx
  core --> state[(user tables)]
  core --> ws[workspaces/]
  subgraph home [ENGOS_HOME, default ~/.engineering-os]
    idx --- state
    ws
    bk[backups/]
  end
```

| Layer | May import | Responsibility |
|---|---|---|
| `eng.commands.*` | `eng.core`, `eng.ui` | parse arguments, talk to the user, nothing else |
| `eng.ui` | `eng.core.app` | streams, colour, tables, prompts; injectable for tests |
| `eng.core.*` | standard library, PyYAML | all rules and all storage; never prints, never exits |

Dependency order inside the core: `errors`, `paths`, `db`, `app`, `textutil`, `grading`,
`content_parse`, `content`, `activity`, then `search`, `chapters`, `quiz`, `srs`, `challenges`, `labs`,
`assessments`, `interview`, `projects`, `career`, then `mastery`, `backup`, `export`.

## Decisions and their reasons

- **The repository is read-only at run time.** Progress lives in `$ENGOS_HOME`, so `git pull` cannot
  destroy it and it cannot be committed by accident.
- **User tables have no foreign keys into the index.** History survives a chapter being renamed or
  removed; the index can be dropped at any time.
- **Two-phase incremental index.** Each file is parsed alone (cacheable by mtime and size); everything that
  needs two files (duplicates, dangling links, siblings) is recomputed from the cached records when
  anything changed. Other commands refresh the index themselves, so `eng index` is only needed to see problems.
- **Bad content is reported, never raised.** One broken YAML file must not take the tool down.
- **Answers are kept out of the index**: `solution/`, `solutions/`, `hints.md` and model interview answers
  are not searchable. Flashcard backs are (they are lookup material, not exercises).
- **Workspaces.** Challenges are self-contained and copied flat. Labs reference shared code by relative path,
  so a lab workspace mirrors the repository layout: `workspaces/<id>/<repository path of the lab>`, beside
  copies of the chapter's `examples/` and `firmware-labs/common/` and symlinks to `reusable-libraries/` and
  `third_party/`. Do not edit through those two links: they point at the repository.
- **Tests run in their own process group** with a time limit, output to a file; the whole group is killed at the
  end. This is isolation from accidents, not a sandbox: challenge code runs with your permissions.
- **Explicit transactions** (`isolation_level=None`), WAL mode, and a database snapshot before each migration.
- **A frozen clock** (`ENGOS_NOW`, or `clock=` in `open_app`) makes scheduling testable.
- **Commands are discovered**, not listed, so contributors add a file instead of editing a shared one.

## Environment variables

| Variable | Effect |
|---|---|
| `ENGOS_ROOT` | repository location (an error if it is wrong; no silent fallback) |
| `ENGOS_HOME` | user data directory |
| `ENGOS_NOW` | freeze the clock at an ISO-8601 time (tests, demos) |
| `ENGOS_DISABLE_FTS` | force the `LIKE` search |
| `NO_COLOR`, `PAGER` | the usual meanings |

## Settings (`$ENGOS_HOME/config.json`, optional)

`new_cards_per_day` (15), `reviews_per_day` (120), `quiz_pass_percent` (80), `backup_keep_last` (10),
`backup_keep_monthly` (12), `lane` (null; overrides the suggested chapter order, e.g. `[[1, null], [3, [1, 2, 3]]]`).
A malformed file is reported and ignored, never overwritten.
