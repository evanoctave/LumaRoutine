---
id: root-readme
title: Engineering OS
type: doc
domain: meta
tags: [readme]
updated: 2026-12-23
---

# Engineering OS

A permanent, offline, personal engineering training system for a computer-engineering student
heading into embedded/firmware and systems software: textbook, knowledge base, tested libraries,
labs, debugging and programming challenges, assessments, interview preparation, career tracking
and flagship-project documentation, with a command-line tool and a local web app on top.
It runs on your own machine and depends on no AI service or paid API.

> **Status: under construction.** The foundation (contracts, validators, QEMU firmware kit, test
> framework, build system) is in place and verified. Content and software are being built in
> waves; much of what is planned does not exist yet. [PROGRESS.md](PROGRESS.md) states exactly
> what exists and what was actually run. Nothing has been tested on physical hardware.

## Start here

| If you want to ... | Go to |
|---|---|
| see what exists and what is verified | [PROGRESS.md](PROGRESS.md) |
| understand how to use, maintain and extend this | [HANDOFF.md](HANDOFF.md) |
| browse everything | [MASTER_INDEX.md](MASTER_INDEX.md) |
| read the textbook | [textbooks/TABLE_OF_CONTENTS.md](textbooks/TABLE_OF_CONTENTS.md) |
| know the rules every file follows | [docs/CONVENTIONS.md](docs/CONVENTIONS.md) |
| give an AI assistant your context | [MASTER_CONTEXT.md](MASTER_CONTEXT.md) |

## Quick start

```bash
make help          # list the tasks
make validate      # check the content against the contracts
make examples      # build and test the textbook examples
make install       # (once the CLI exists) create .venv and install `eng` and the web app
```

Requirements for the full experience: a C toolchain (gcc or clang, make, cmake), Python 3.10+
with PyYAML, and - for firmware material without a board - `arm-none-eabi-gcc` and
`qemu-system-arm`. On macOS: `brew install cmake arm-none-eabi-gcc qemu`. On Debian/Ubuntu:
`apt install build-essential cmake gcc-arm-none-eabi qemu-system-arm python3-yaml`.

## Principles

1. Mastery comes from doing: problems first, answers stored separately.
2. Truthfulness: "verified" means a command was run; hardware claims need hardware.
3. No fabricated references, numbers or personal facts.
4. You write your own flagship. This repository teaches and tests; it does not do the project.

## Licence

Code and original text: MIT (see [LICENSE](LICENSE)). `third_party/` keeps its own licences.
`personal-context/` is personal data and is not licensed for reuse.
