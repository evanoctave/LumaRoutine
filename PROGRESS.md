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

**Last update:** 2026-12-23 00:30 - build paused by the account's 5-hour usage limit (resets 03:50 UTC).
**Git state:** local commits only. **Nothing has been pushed to any remote** (no destination has been
authorized yet). The working tree lives in a cloud container that can be reclaimed.

## 1. Completed and verified

| Item | Evidence (commands actually run) |
|---|---|
| Repository skeleton, `docs/CONVENTIONS.md` (all content contracts), `LICENSE`, `.gitignore` | written by hand |
| `scripts/validate_content.py` | run on the tree: 0 errors |
| `scripts/check_links.py` | run on the tree: 0 broken |
| `scripts/verify_challenges.py` | written; **not yet exercised on a real challenge** (none finished) |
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

## 2. In flight when the limit hit (drafts - unreviewed, possibly incomplete)

Everything in this section is saved in git as it was at the moment of interruption. Treat it as
draft until this file says otherwise.

| Stream | State on disk | Brief that defines "done" |
|---|---|---|
| Textbook wave 1 (27 chapters: Part 1 all 12, Part 4 chapters 1-15) | Chapter drafts exist for 1.02, 1.03, 4.01, 4.02, 4.03, 4.04 (README + examples + lab + solutions; quiz/flashcards/interview/exercises may be missing). No chapter has passed technical review. The other 21 were not started. | `docs/build-briefs/textbook-wave-1-*.js` |
| Reusable libraries | Partial directories: `c/ringbuf`, `c/cqueue`, `c/mempool`, `c/error`, `c/fsm`, `c/cmdparse`, `c/osal`, `c/threadsafe`. Not yet: crc, serialize, log, timing, hal, packet, telemetry, sched, event, uart, spi, i2c, can, sensor, daq, net, mqtt, config, C++ set. None reviewed. | `docs/build-briefs/reusable-libraries-*.js` |
| Debugging arena (110 challenges planned, 5 per category) | Nothing on disk yet. | `docs/build-briefs/debugging-arena-*.js` |
| `eng` CLI + shared core + web application | Nothing on disk yet. | `docs/build-briefs/engos-platform-*.js` |
| `personal-context/` package | `sources/` (sanitized copies of the roadmap, SENTINEL build guide, topology, winter plan, resume, parts lists, Notion pages, this project's brief), `ABOUT_ME.md`, `ENGINEERING_PROFILE.md`, `context-compact.md`. The other 16 files are not written. | section 2 below + brief section 14 |
| `flagship-projects/SENTINEL/` | Started: `interfaces/protocol.yaml`, node simulator, fault lab, oracle library with tests. The 19 documents, ADRs, harnesses and scaffolding are not written. | brief section 10 |

## 3. Not started

Textbook Parts 2, 3, 5, 6, 7 and Part 4 chapters 16-27 (67 chapters) · knowledge base · project
templates · firmware labs · hardware labs · engineering programming challenges (100) · interview
question bank (500+) and mock-interview content · assessments · company research database ·
accomplishment database · homelab documentation · engineering tools · academic resources ·
research · automation · directory READMEs · final verification pass.

## 4. How to continue

### In the same Claude Code session (after the usage limit resets)

1. Resume each workflow so finished agents are reused and interrupted ones re-run (they are
   instructed to complete partial directories rather than start over):
   `Workflow({scriptPath: <script>, resumeFromRunId: <run id>})` for
   `textbook-wave-1` (`wf_9fda570a-143`), `reusable-libraries` (`wf_8c8b3a34-0bf`),
   `engos-platform` (`wf_fcc687c3-d23`), `debugging-arena` (`wf_c08b6dd7-026`).
2. Re-send the personal-context and SENTINEL tasks (their partial output is on disk).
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

* **Durability:** no remote exists. Until a repository is created/authorized and the work is
  pushed, a container reclaim would lose everything.
* `verify_challenges.py` has not yet been proven against a real challenge.
* Drafts in section 2 have not been checked for accuracy by a second pass.
* The SENTINEL "handbook" referenced by the build guide (fault matrix, layout) was not found in
  Drive, Notion or the artifact list - Evan must export it by hand.
