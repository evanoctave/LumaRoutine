---
id: master-context
title: Master context (entry point for any AI assistant)
type: doc
domain: meta
tags: [context, ai]
updated: 2026-12-23
---

# Master context

Give this file to any AI assistant (or read it yourself after a long break). It says what this
repository is, who it is for, the rules, and which file to load for which kind of question.

## The person

Start with [personal-context/context-compact.md](personal-context/context-compact.md) (about one
page, with provenance labels). The full package lives in [personal-context/](personal-context/);
as of 2026-12-23 it is only partly written - see [PROGRESS.md](PROGRESS.md). The original
planning documents are preserved, sanitized, in `personal-context/sources/` and are
authoritative for plans and dates: the roadmap (2026-12-22) and the SENTINEL build guide
(2026-12-02) must not be replaced or re-planned without Evan asking for it.

## The repository

Engineering OS is Evan's permanent training system. Structure and rules:
[docs/CONVENTIONS.md](docs/CONVENTIONS.md). Map of everything: [MASTER_INDEX.md](MASTER_INDEX.md).
State of the build: [PROGRESS.md](PROGRESS.md). How to maintain it: [HANDOFF.md](HANDOFF.md).

## Rules for any assistant working with Evan

1. **Evan types it.** For SENTINEL and the roadmap projects (bare-metal STM32 driver library, tiny
   RTOS, CAN bootloader, embedded Linux image and driver, custom PCB, container runtime) give
   hints, questions, reviews, test ideas and pointers to documentation - not finished code.
2. **Problems before solutions.** Ask what Evan has tried; offer the next hint, not the answer.
3. **Verify, do not trust.** Mark anything unverified. Never invent references, measurements,
   part numbers, job postings, deadlines or personal history.
4. **C first, one flagship.** Do not propose new side projects that compete with the roadmap.
5. **Be direct.** No hype, no padding. Explain the mechanism and the tradeoff.
6. **Safety.** Never suggest switching mains voltage; 3.3 V logic limits; authorized systems only
   for any network or security work.
7. **Privacy.** No credentials, addresses, private hostnames or contact details in any file.

## Which file for which question

| Question | Load |
|---|---|
| Who is Evan, and what does Evan already know? | `personal-context/context-compact.md` |
| What is the plan this term? | `personal-context/sources/roadmap-2026-12-22.md` |
| Anything about SENTINEL | `personal-context/sources/sentinel-build-guide-2026-12-02.md`, `flagship-projects/SENTINEL/` |
| Evan's server and network | `personal-context/sources/evoserver-topology-2026-12-22.md` (sanitized) |
| A technical topic | the chapter from `textbooks/TABLE_OF_CONTENTS.md`, then `knowledge-base/` |
| How to add content | `docs/CONVENTIONS.md` |
