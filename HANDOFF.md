---
id: handoff
title: Handoff
type: doc
domain: meta
tags: [handoff, maintenance]
updated: 2026-12-23
---

# HANDOFF

This file explains how to use, verify, maintain and extend Engineering OS without the assistant
that started it. It is written for Evan first, and for any future collaborator or AI second.
The current build state is in [PROGRESS.md](PROGRESS.md) - read that before trusting anything.

## What this repository is

A self-contained engineering training system: a textbook, a knowledge base, tested libraries,
labs, debugging and programming challenges, assessments, interview preparation, career tracking,
flagship-project documentation, and the software (`eng` CLI, local web app) that ties them
together. Everything is plain Markdown, YAML, C/C++ and Python. Nothing depends on an AI service
or a paid API.

## How it is organised

* [docs/CONVENTIONS.md](docs/CONVENTIONS.md) is the contract. Every content type has a fixed
  layout and manifest; the tools discover content from those, so a file that follows the contract
  appears in the CLI and the web app with no extra work.
* [MASTER_INDEX.md](MASTER_INDEX.md) is generated from the tree (`make index`).
* [textbooks/TABLE_OF_CONTENTS.md](textbooks/TABLE_OF_CONTENTS.md) lists all 94 planned chapters
  with permanent ids that everything else cross-references.
* [personal-context/](personal-context/) holds who the system is for. It contains personal
  information: keep the repository private, or remove that directory before publishing.

## How to check that things still work

```bash
make validate      # every content file against the contracts
make links         # internal links and wikilinks
make examples      # build and test every textbook example
make verify        # every challenge: broken tree fails, reference solution passes
make test-libs     # reusable libraries (SAN=1 for sanitizers)
make test-platform # CLI and web-app test suites (once they exist)
```

A result counts as "verified" only when one of these commands was run and passed on the machine
named in PROGRESS.md. Nothing has been validated on physical hardware; hardware labs say so
individually.

## How to add or change content

1. Follow the layout for that content type in `docs/CONVENTIONS.md`.
2. Run `python3 scripts/validate_content.py <path>`; for challenges and firmware labs also
   `python3 scripts/verify_challenges.py <dir>`.
3. `make index`, commit.

Rules that must survive every future edit: problems before solutions (answers live in separate
`solutions/` or `solution/` directories); no fabricated references, measurements or personal
facts; no secrets, addresses or private hostnames; and **Evan writes his own flagship and roadmap
projects** - this repository provides teaching, harnesses and simulators, never finished
implementations of them.

## How to continue the build

See PROGRESS.md section 4. The exact specifications used so far are preserved in
[docs/build-briefs/](docs/build-briefs/): per-chapter scopes, per-library requirements, the
22 debugging-arena category briefs and the platform specification. They are readable as plain
text and can be given, one unit at a time, to any assistant (or followed by hand).

## What Evan must do himself

* Create/authorize a private GitHub repository for this tree and push it (nothing is pushed yet).
* Export from Claude before the subscription ends: the conversation history (Settings > Privacy),
  the SENTINEL handbook, and the items listed in `personal-context/sources/download-before-cancel-2026-12-22.md`.
* Answer the open questions collected in `personal-context/` once that package is complete.
* Run the hardware labs on real hardware and record the results - no lab here is physically
  validated.

## Known limitations

See PROGRESS.md sections 2, 3 and 6. In short: the build was interrupted early; most planned
content does not exist yet and what exists beyond the foundation is unreviewed draft.
