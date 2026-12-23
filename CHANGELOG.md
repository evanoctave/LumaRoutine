---
id: changelog
title: Changelog
type: doc
domain: meta
tags: [changelog]
updated: 2026-12-23
---

# Changelog

Format: newest first. One entry per significant module, with what was verified.

## 2026-12-23

* Checkpoint commit of the first build wave while in flight (textbook chapter drafts 1.02, 1.03,
  4.01-4.04; partial libraries; partial personal-context and SENTINEL scaffolding). Unreviewed.
* Added `scripts/build_master_index.py`, `scripts/check_examples.py`, root `Makefile`,
  `README.md`, `PROGRESS.md`, `HANDOFF.md`, `MASTER_CONTEXT.md`, `docs/build-briefs/`.
* Added the library build system (`reusable-libraries/cmake/`), the library standard, and
  `c/common` (status codes) - tested with gcc, clang and sanitizers.

## 2026-12-22

* Repository initialised. `docs/CONVENTIONS.md`, content validators, challenge verifier, link
  checker, QEMU STM32F4 bare-metal kit (verified under QEMU 8.2.2), `utest.h`, vendored CMSIS
  headers, textbook table of contents (94 chapters), compact personal context.
