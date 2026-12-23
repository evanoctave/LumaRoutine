---
id: progress
title: Progress log
type: doc
domain: meta
tags: [progress, status]
updated: 2026-12-23
---

# PROGRESS

Single source of truth for what exists, what was actually verified, and what to do next.
Updated after every significant module. Times are UTC.

**Last update:** 2026-12-23 00:55 - **paused at Evan's request** (he had to leave). Before that, all
four build streams had been stopped by the account's usage limit at about 00:45 (most of their
agents were already lost at 00:20). Partial output is committed. Nothing is scheduled to restart
by itself; section 4 says exactly how to continue.
**Git state:** full history is local only, in a cloud container that can be reclaimed.
A **public-safe snapshot** (no `personal-context/`, no `flagship-projects/`, no `docs/build-briefs/`)
is pushed to branch `claude/loving-cray-pxh422` of the LumaRoutine repository as an orphan commit -
see section 7. The full tree still needs a **private** repository.

## 1. Completed and verified

| Item | Evidence (commands actually run) |
|---|---|
| Repository skeleton, `docs/CONVENTIONS.md` (all content contracts), `LICENSE`, `.gitignore` | written by hand |
| `scripts/validate_content.py` | run on the tree: 0 errors |
| `scripts/check_links.py` | run on the tree: 0 broken |
| `scripts/verify_challenges.py` | run on 13 finished debugging challenges: 13 PASS (broken tree fails, solution overlay passes) |
| `scripts/build_master_index.py` | run; generates `MASTER_INDEX.md` |
| `scripts/check_examples.py` | run on chapter 1.02: 4 OK (examples, lab skeleton build, solutions, lab solution) |
| `firmware-labs/common/qemu-stm32f4/` (linker script, startup, semihosting, USART2 console, `qemu.mk`) | `example-hello`: built with arm-none-eabi-gcc 13.2.1, ran under QEMU 8.2.2 `netduinoplus2`, printed over USART2, counted SysTick interrupts, exit 0. Not run on hardware. |
| `reusable-libraries/c/test-framework/utest.h` | self-test with gcc and clang, `-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion` |
| `reusable-libraries/cmake/` (`EngosCommon.cmake`, `lib.mk`), `reusable-libraries/CMakeLists.txt`, `docs/LIBRARY_STANDARD.md` | used by `c/common` |
| `reusable-libraries/c/common/` (status codes, helper macros) | `make test`, `make SAN=1 test`, `CC=clang make test`, whole-tree CMake build + ctest: all passed |
| `third_party/cmsis/` (CMSIS-Core 5.9.0 headers, ST `cmsis_device_f4` v2.6.10 headers, licences) | fetched from the official GitHub repositories; spot-checked |
| `textbooks/TABLE_OF_CONTENTS.md` (7 parts, 94 chapters, permanent ids) | written by hand |
| Root `Makefile` | `make index` path exercised; other targets depend on modules still being built |

Toolchain used in the build container (Ubuntu 24.04, x86-64): gcc 13.3, clang 18.1 (+ compiler-rt
sanitizers), cmake 3.28, arm-none-eabi-gcc 13.2.1, QEMU 8.2.2, Python 3.13, SQLite 3.55 (FTS5).
**Nothing in this repository has been run on macOS or on physical hardware.**

## 2. Partially built (state on disk at 00:50, measured)

| Stream | State on disk | Evidence | Brief that defines "done" |
|---|---|---|---|
| Textbook wave 1 (27 chapters) | **1.02, 1.03**: complete (README, examples, exercises, solutions, lab, quiz, flashcards, interview bank) - not independently reviewed. **1.04**: all but quiz/flashcards/interview. **1.01**: README, examples, exercises, solutions; no lab/quiz/flashcards/interview. **4.01-4.04**: README drafts and some solution code only. Other 19: not started. | `check_examples.py` on 1.02 and 1.03: all OK (gcc). Authors report gcc + clang, plain and sanitizer builds passing. | `docs/build-briefs/textbook-wave-1-*.js` |
| Reusable libraries | Tests pass: `c/common`, `c/ringbuf`, `c/cqueue`, `c/mempool`, `c/error`, `c/osal`, `c/threadsafe`, `c/timing`. READMEs exist only for common, ringbuf, cqueue. Incomplete (do not build): `c/fsm`, `c/log`, `c/cmdparse`. Not started: crc, serialize, hal, packet, telemetry, sched, event, uart, spi, i2c, can, sensor, daq, net, mqtt, config, C++ set. No library has been reviewed. | `make test` in each directory (gcc 13.3): 100% passed for the eight listed | `docs/build-briefs/reusable-libraries-*.js` |
| Debugging arena (110 planned) | **13 verified**: 001, 002, 006, 007, 011, 012, 016, 017, 018, 021, 022, 031, 032. Ten more directories are partial (003, 008, 013, 019, 023, 026, 033, 036, 037, 038). | `python3 scripts/verify_challenges.py`: 13 passed, 0 failed (broken tree fails, solution passes) | `docs/build-briefs/debugging-arena-*.js` |
| `eng` CLI + shared core + web app | `engineering-cli/eng/core/` modules written (about 4,400 lines: paths, content indexer, db, search, srs, quiz grading, challenges, labs, assessments, interview, activity). No commands, no tests run by the orchestrator, no web application. | none yet | `docs/build-briefs/engos-platform-*.js` |
| `personal-context/` package | `sources/` (sanitized copies of the roadmap, SENTINEL build guide, topology, winter plan, resume, parts lists, Notion pages, this project's brief), `ABOUT_ME.md`, `ENGINEERING_PROFILE.md`, `context-compact.md`. Remaining 16 files + README + manual-export checklist: in progress. | - | brief section 14 |
| `flagship-projects/SENTINEL/` | 57 files: `interfaces/`, node simulator, fault lab, oracle library with tests, `adr/`, `harnesses/`, `scaffolding/` started; the documents under `docs/` are not written. | not yet run by the orchestrator | brief section 10 |
| Knowledge base | `knowledge-base/_meta/vault-manifest.yaml` only: the planned vault (31 groups, 515 unique note names, 23 maps). No notes yet. | uniqueness of names asserted by the generator | CONVENTIONS section 4 |

## 3. Not started

Textbook Parts 2, 3, 5, 6, 7 and Part 4 chapters 16-27 (67 chapters) · knowledge base · project
templates · firmware labs · hardware labs · engineering programming challenges (100) · interview
question bank (500+) and mock-interview content · assessments · company research database ·
accomplishment database · homelab documentation · engineering tools · academic resources ·
research · automation · directory READMEs · final verification pass.

## 4. How to continue

### Budget reality (measured 2026-12-23)

Thirty parallel agents on the largest model exhausted the usage allowance in under half an hour
(twice). The remaining work is therefore run with: cheaper model tiers for bulk authoring, about a
dozen agents at a time, authors verifying their own work by building and running it, and
independent review only where budget remains. Unreviewed content keeps `status: draft`.

### Measured cost profile (use it when relaunching)

* One complete chapter (author only, largest model, high effort) cost about 17-21 USD of
  API-equivalent usage: ~70 turns, context growing from 72k to ~360k tokens, ~260k output tokens.
  Roughly a third each went to output, cache writes and cache re-reads.
* Cheaper per unit: split a chapter across two or three smaller agents (text; exercises, solutions
  and lab; quiz, flashcards and interview bank), ask for few large tool calls, use medium effort
  or a cheaper model tier for bulk authoring, and keep total concurrency near a dozen agents.
* Sonnet and Opus tier agents answered normally at 00:47, minutes after the limit message.

### In the same Claude Code session

1. Relaunch each stream from its brief with the unfinished items only (agents are instructed to
   complete partial directories rather than start over). The original run ids, if a plain resume
   is preferred:
   `Workflow({scriptPath: <script>, resumeFromRunId: <run id>})` for
   `textbook-wave-1` (`wf_9fda570a-143`), `reusable-libraries` (`wf_8c8b3a34-0bf`),
   `engos-platform` (`wf_fcc687c3-d23`), `debugging-arena` (`wf_c08b6dd7-026`).
2. If the personal-context or SENTINEL agent stops, re-send its task (partial output is on disk).
3. After each stream finishes: `make validate links`, `python3 scripts/verify_challenges.py <dirs>`,
   `python3 scripts/check_examples.py`, commit, update this file.
4. Then the remaining waves in priority order (section 3).

### In a new session, with another assistant, or by hand

1. Read `docs/CONVENTIONS.md` (the contract) and this file.
2. The files in `docs/build-briefs/` contain the exact per-unit specifications (scope of every
   chapter in wave 1, every library, every arena category, the platform). They are plain text
   inside JavaScript; any capable assistant or a human can work from them one unit at a time.
3. One unit = one chapter / one library / five challenges. Finish it, run the validators named in
   `docs/CONVENTIONS.md` section 15, commit, add a line to section 1 of this file.
4. Never mark something verified here unless the command was run.

## 5. Decisions made so far (reversible)

* Content contracts and id schemes: `docs/CONVENTIONS.md`.
* Reference hardware: NUCLEO-F446RE (planned purchase, not confirmed owned); QEMU `netduinoplus2`
  for everything that must run without a board.
* Software stack for the application: Python 3.10+, Flask, SQLite, server-rendered HTML, no build
  step; CLI package `eng` holds the shared core; user data in `~/.engineering-os/`.
* Library prefix `eos_`, shared status codes in `eos/status.h`.
* The repository is self-contained in `engineering-os/` and was initialised as its own git
  repository so that the unrelated LumaRoutine repository is not modified.

## 6. Known issues and open risks

* **Durability:** only the public-safe snapshot is off the container (section 7). The personal
  context package, the SENTINEL material, the build briefs and the commit history exist only in
  the container until a private repository is created and the full tree is pushed to it.
* Drafts in section 2 have not been checked for accuracy by a second pass.
* The SENTINEL "handbook" referenced by the build guide (fault matrix, layout) was not found in
  Drive, Notion or the artifact list - Evan must export it by hand.

## 7. Backups

| What | Where | Contents |
|---|---|---|
| Public-safe snapshot | branch `claude/loving-cray-pxh422` of the LumaRoutine repository (a **public** repository), orphan commits unrelated to that project's history - do not merge it | Everything except `personal-context/`, `flagship-projects/`, `docs/build-briefs/`. First snapshot 2026-12-23 00:30 (477 files); refreshed at each milestone. |
| Full tree with history | **not pushed yet** - needs a private repository named `engineering-os` | everything |

Once the private repository exists: push `main` there, then delete the snapshot branch from
LumaRoutine (it is only a stop-gap).
