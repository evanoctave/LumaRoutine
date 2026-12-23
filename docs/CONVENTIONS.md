# Engineering OS — Conventions and Content Contracts

**Audience:** anyone (human, local LLM, AI agent) who adds or edits anything in this repository.
**Why this exists:** the CLI (`eng`) and the web app discover content purely through the paths and
manifests defined here. If a file follows the contract, it shows up in the app with zero glue code.
`scripts/validate_content.py` enforces the contract; `scripts/verify_challenges.py` proves every
challenge is sound (broken version fails, reference solution passes).

---

## 0. Ground rules (non-negotiable)

1. **Truthfulness.** Never claim something was built, run, measured, or hardware-tested unless it
   actually was. Every code-bearing unit records what was really executed in a `verified:` field
   (see §2). Nothing in this repo has been validated on physical hardware unless a file says so
   with a date and a name. The words "tested", "verified", "works" must be backed by a command
   that was actually run.
2. **No fabricated references.** Cite only sources you are certain exist. Cite by title + section
   name when unsure of a page number. Never invent page numbers, DOIs, quotes, part numbers,
   register bit positions, prices, or URLs. Allowed URL roots are listed in §9. When a fact
   could not be checked, write `(unverified)` next to it.
3. **Problems before solutions.** Exercises, challenges and labs never contain their own answers.
   Answers live in a `solutions/` (textbook) or `solution/` (challenge, lab) directory.
4. **No filler.** No placeholder files, no "TODO: write this", no lorem ipsum, no repeated
   boilerplate paragraphs. A smaller correct thing beats a larger hollow thing. If something is
   not done, say so in that directory's `README.md` under **Not implemented**.
5. **No secrets and no personal contact data.** No credentials, tokens, keys, phone numbers,
   street addresses, or private hostnames/IPs in any file. Use placeholders like
   `<TAILSCALE_IP>` and `example.com`.
6. **It must outlive AI.** Everything works offline with open-source tools. No paid APIs. No
   dependency on any AI service.
7. **The learner types the flagship.** Nothing here may contain a finished implementation of a
   SENTINEL component or of the numbered roadmap projects (STM32 driver library, tiny RTOS, CAN
   bootloader, …). Teaching material, interfaces, harnesses, and *differently-scoped* examples
   are fine; drop-in solutions to those specific projects are not.

## 1. The reader

Evan — computer engineering undergraduate at CSU Fullerton, 3 of 8 semesters done as of
December 2026, graduating May 2029. Target lanes: **embedded/firmware** and **infra/systems
software**. See `personal-context/context-compact.md` for the short profile.

Assume: comfortable with C++ at a data-structures-course level (CPSC 131), Python, Git, Linux
shell basics, Docker, Arduino-level microcontroller use (ESP32/M5Stack, Arduino Uno), Calculus
I–III, physics (mechanics, E&M), introductory digital logic (EGEC 180).

Do **not** assume: register-level C, reading a reference manual, RTOS concepts, circuit analysis
beyond physics (EGEC 203 starts Spring 2027), oscilloscope/logic-analyzer experience, assembly,
linker scripts, kernel programming.

Write for an intelligent adult who wants the real mechanism, not an analogy that falls apart.
Start from first principles, reach professional depth. Explain *why* before *how*. Prefer one
precise sentence to three vague ones.

### Reference platforms

| Role | Platform | Status | Notes |
|---|---|---|---|
| Primary MCU | ST **NUCLEO-F446RE** (STM32F446RE, Cortex-M4F, ref. manual RM0390) | planned purchase, **not confirmed owned** | All register-level teaching targets this part. On-board ST-LINK. |
| No-hardware MCU | **QEMU** `qemu-system-arm -M netduinoplus2` or `olimex-stm32-h405` (STM32F405, Cortex-M4) and `-M mps2-an385` / `lm3s6965evb` (Cortex-M3) | available everywhere | Use for anything that must be *run* without a board. Say which machine was used. |
| Secondary MCU | ESP32 (M5Stack unit and an ESP32-WROOM-32D devkit), ESP-IDF | owned, exact models unconfirmed | Wi-Fi/BLE material. |
| Tertiary | Arduino Uno | owned | Only for quick experiments. |
| Embedded Linux | Raspberry Pi Zero 2 W | possibly owned (unconfirmed) | Buildroot / driver work; QEMU `virt` as fallback. |
| Dev host | MacBook Air (Apple Silicon, macOS) + a Linux VM; server `evoserver` (x86-64, Ubuntu Server) | owned | Host code must build on **Linux and macOS**, x86-64 and arm64. |

Official CMSIS headers are vendored in `third_party/cmsis/` (`device-stm32f4/stm32f446xx.h`,
`stm32f405xx.h`, `core/core_cm4.h`). **Check every STM32 register name, bit name, and address
against those headers before writing it down.** FreeRTOS kernel sources are fetched (not
vendored) into `third_party/freertos-kernel/` by `scripts/fetch_third_party.sh`.

## 2. Front matter (all Markdown content files)

Every chapter, knowledge-base note, lab, challenge README, assessment and doc starts with YAML
front matter:

```yaml
---
id: tb-4-05-interrupts            # globally unique, kebab-case, stable forever
title: Interrupts and Exceptions
type: chapter                     # chapter | note | moc | reference | glossary | procedure | lab |
                                  # challenge | assessment | template | doc | adr | guide
domain: embedded                  # c | cpp | architecture | toolchain | embedded | rtos | electronics |
                                  # digital | fpga | pcb | linux | os | networking | systems | security |
                                  # robotics | debugging | career | math | meta
tags: [interrupts, nvic, cortex-m]
difficulty: 3                     # 1 (intro) … 5 (expert)
status: draft                     # draft | reviewed
prerequisites: [tb-4-01-microcontroller-architecture]   # ids; may be empty
next: [tb-4-06-timers-and-pwm]                         # ids; may be empty
verified: "examples built with gcc 13.3 -std=c11 on Linux x86-64 and run; QEMU netduinoplus2 demo run; not hardware-tested"
updated: 2026-12-22
---
```

The `README.md` of a challenge, lab, assessment or template may carry the same `id` as the manifest
beside it (they describe one item); every other id is unique across the repository.

`README.md` files that only describe a directory use `type: doc` and may omit
`difficulty/prerequisites/next/verified`.

## 3. Textbook chapters

Location: `textbooks/<NN-part-slug>/<NN-chapter-slug>/`. The full table of contents with every
chapter id is `textbooks/TABLE_OF_CONTENTS.md` — use those ids for cross-links.

```
<NN-chapter-slug>/
  README.md          the chapter
  examples/          compilable examples + Makefile (make, make run, make clean)
  exercises.md       exercises only
  solutions/         solutions.md (+ source files); NEVER linked inline from exercises
  lab.md             practical lab (1–3 h); skeleton in lab/, reference in solutions/lab/
  lab/
  quiz.yaml          knowledge check (§5)
  flashcards.yaml    spaced-repetition deck (§6)
  interview.yaml     interview questions with model answers (§7)
```

`README.md` section order (keep these exact H2 headings so tools can find them):

1. `# <part>.<NN> — <Title>` then a `> **Why this matters**` block quote (2–4 sentences).
2. `## Learning objectives` — measurable ("After this chapter you can …").
3. `## Prerequisites and where this leads` — links by relative path.
4. Numbered concept sections: `## 1. …`, `## 2. …` — the body. Mermaid diagrams, math
   (`$…$`, `$$…$$`), annotated code. First principles → professional depth.
5. `## Worked example` — end-to-end, code in `examples/`, with **real captured output**.
6. `## Common mistakes` — each as *symptom → cause → fix → how to catch it earlier*.
7. `## In industry` — concrete uses, real codebases/products/standards, tools professionals use.
8. `## Reading the documentation` — which official document/section to read and how to navigate it.
9. `## Practical lab` — one paragraph + link to `lab.md`.
10. `## Exercises` — link to `exercises.md` (solutions in `solutions/`, state that they are separate).
11. `## Knowledge check` — link to `quiz.yaml`; mention `eng quiz <chapter-id>`.
12. `## Interview questions` — list the questions only (answers are in `interview.yaml`).
13. `## Summary` — key takeaways.
14. `## References` — per §9.

Targets: README 4,000–7,000 words excluding code (depth over breadth); 8–12 exercises of mixed
kind (concept, predict-the-output, analysis, implementation, debugging, design), marked ★–★★★★;
quiz 10–15 questions; 15–25 flashcards; 6–10 interview questions.

Every code listing longer than ~8 lines lives in `examples/` and is included in the README as an
excerpt with a path comment. Everything in `examples/` compiles with zero warnings under the
flags in §8 and is actually run; outputs printed in the chapter are pasted from the real run.

## 4. Knowledge base

Location: `knowledge-base/` — an Obsidian vault (plain Markdown, also readable on GitHub).
One concept per note, 150–600 words: definition, the essential formula/table/snippet, pitfalls,
links. The textbook teaches; the KB is the lookup layer — **never copy chapter prose into notes**,
link to the chapter instead.

```
knowledge-base/
  00-maps/            Maps of Content (type: moc), one per discipline + HOME.md
  c/ cpp/ architecture/ toolchain/ embedded/ protocols/ rtos/ electronics/ digital/
  linux/ networking/ debugging/ security/ robotics/ math/ patterns/ principles/
  reference-sheets/   dense one-page cheat sheets (type: reference)
  procedures/         step-by-step debugging / bring-up procedures (type: procedure)
  snippets/           short reusable code snippets, each compiled (type: note, tag: snippet)
  glossary/           glossary files per domain (type: glossary)
  projects/           project-specific knowledge (SENTINEL, homelab, roadmap projects)
  academic/           course notes scaffolds
  scripts/            validate_links.py, build_index.py, find_duplicates.py
```

* File name = note id = kebab-case, unique across the vault (`volatile-keyword.md` → `id: kb-volatile-keyword`).
* Links between notes use Obsidian wikilinks by file name: `[[volatile-keyword]]` or
  `[[volatile-keyword|volatile]]`. Links to anything outside the vault use relative Markdown links.
* Front matter as §2 plus `aliases: [..]` (optional) and `sources: [..]` (chapter ids / references).
* Every note ends with a `## Related` list of wikilinks. Every note is reachable from at least
  one MOC.
* RAG-friendly: self-contained notes, descriptive H1 equal to `title`, no "see above", acronyms
  expanded on first use.

## 5. Quiz files — `quiz.yaml`

```yaml
quiz_id: tb-4-05-interrupts-quiz        # unique
source: tb-4-05-interrupts              # id of the chapter/lab/assessment it belongs to
title: "Interrupts and Exceptions — knowledge check"
questions:
  - id: q01                             # unique within the file
    type: mcq                           # mcq | multi | truefalse | short | numeric
    prompt: |
      Markdown allowed. Code in fenced blocks.
    choices: ["…", "…", "…", "…"]       # mcq/multi only
    answer: 2                           # mcq: 0-based index | multi: [0,3] | truefalse: true/false
                                        # short: "text" or ["accepted", "alternatives"] | numeric: 3.3
    tolerance: 0.05                     # numeric only (absolute)
    explanation: |
      Why the answer is right AND why the tempting wrong answers are wrong.
    tags: [nvic]
    difficulty: 2                       # 1..5
```

Questions must test understanding (predict behaviour, find the bug, choose the design), not
recall of trivia. Distractors must be plausible mistakes real engineers make.

## 6. Flashcards — `flashcards.yaml`

```yaml
deck_id: tb-4-05-interrupts-cards
source: tb-4-05-interrupts
title: "Interrupts and Exceptions"
cards:
  - id: c01
    front: "What must an ISR do before returning from a level-triggered peripheral interrupt?"
    back: "Clear the peripheral's interrupt flag (the source), otherwise the ISR re-enters immediately."
    tags: [isr]
```

One fact per card, answerable in under 15 seconds, phrased so the answer is unambiguous.

## 7. Interview questions — `interview.yaml` and `interview-preparation/question-bank/*.yaml`

```yaml
bank_id: iq-c-language                 # unique
category: c-language                   # c-language | cpp | embedded | rtos | architecture | os | linux |
                                       # networking | electronics | digital-logic | debugging |
                                       # firmware-design | system-design | hardware-design | behavioral | dsa
source: tb-1-07-undefined-behavior     # optional: chapter id for chapter-level banks
title: "C language"
questions:
  - id: iq-c-001                       # globally unique
    question: |
      What does `volatile` tell the compiler, and name two places firmware requires it.
    level: intern                      # intern | new-grad | experienced
    difficulty: 2                      # 1..5
    tags: [volatile, qualifiers]
    answer: |
      A complete model answer in the voice of a strong candidate (4–12 sentences or code).
    key_points:                        # what an interviewer listens for (used for self-grading)
      - "Every access is an observable side effect; the compiler may not cache or elide it"
      - "Memory-mapped registers"
      - "Variables shared with an ISR (and why volatile alone is not atomicity)"
    follow_ups: ["Is `volatile` enough to make `counter++` safe between ISR and main? Why not?"]
    common_mistakes: ["Saying volatile makes access atomic or thread-safe"]
    references: [tb-1-08-preprocessor-linkage-and-qualifiers]
```

Chapter-level banks use ids `iq-<chapter-id>-NN`. Behavioral questions use `answer` for a
STAR-structure *guide* and must not invent experiences for Evan.

## 8. Code standards

| Language | Standard | Flags / tools |
|---|---|---|
| C | C11 (`-std=c11`) | `-Wall -Wextra -Wpedantic -Werror`; libraries add `-Wshadow -Wconversion -Wstrict-prototypes`. Clean under `-fsanitize=address,undefined`. |
| C++ | C++20 | `-Wall -Wextra -Wpedantic -Werror`; no compiler extensions (`CMAKE_CXX_EXTENSIONS OFF`). |
| Bare-metal | C11, `arm-none-eabi-gcc`, `-mcpu=cortex-m4 -mthumb` (or `cortex-m3` for mps2/lm3s) | `-ffreestanding -nostdlib` unless newlib is the point; own linker script + startup. |
| Python | 3.10+ | stdlib first; type hints; `pytest`. Allowed deps: PyYAML, Flask, Markdown, Pygments, pyserial. |
| Shell | bash | `set -euo pipefail`; shellcheck-clean. |
| Verilog | SystemVerilog-2012 subset | must simulate with Icarus Verilog (`iverilog -g2012`) and lint with Verilator. |

* Every buildable unit has a `Makefile` (or `CMakeLists.txt`) with `all`, `test` (exit ≠ 0 on
  failure) and `clean`. Support `make SAN=1` for sanitizer builds where meaningful.
* **Portability:** host code builds on Linux (gcc, clang) *and* macOS (Apple clang), x86-64 and
  arm64. No x86-only assumptions, no glibc-only calls, no GNU extensions unless the unit is
  explicitly Linux-only (then say so in its README and manifest `platforms: [linux]`).
  Do not rely on LeakSanitizer or Valgrind for automated pass/fail (unavailable on Apple
  Silicon macOS) — count allocations in the test instead; mention the tools as *investigation*
  aids. Tests that open sockets bind to port 0 (ephemeral).
* Tests must be deterministic. A race-condition test has to fail reliably on the broken code
  (stress loop + invariant check and/or `-fsanitize=thread`), not "sometimes".
* No dynamic allocation in code meant for firmware unless the unit is about allocation. Say so.
* Comments explain *why*. Public headers carry Doxygen-style API docs.
* Unit tests for C use the single-header framework `reusable-libraries/c/test-framework/utest.h`
  (or plain `assert`+exit codes inside challenges, to keep challenges self-contained).
* Licence: code is MIT (see `LICENSE`). Third-party code is never pasted in; it is fetched by
  `scripts/fetch_third_party.sh` or lives in `third_party/` with its own licence file.

## 9. References policy

Cite by exact title (and edition/section when certain). Allowed stable URL roots — anything else
is cited by title only:

`man7.org/linux/man-pages` · `kernel.org/doc` · `rfc-editor.org/rfc/rfcNNNN` · `en.cppreference.com` ·
`gcc.gnu.org/onlinedocs` · `sourceware.org/binutils/docs` · `sourceware.org/gdb` · `clang.llvm.org/docs` ·
`cmake.org/cmake/help/latest` · `www.gnu.org/software/make/manual` · `docs.espressif.com/projects/esp-idf` ·
`www.freertos.org` · `docs.zephyrproject.org` · `developer.arm.com/documentation` · `riscv.org/technical/specifications` ·
`www.st.com` (product pages; name documents by number, e.g. RM0390, DS10693, AN4013, PM0214) ·
`www.nxp.com` (UM10204 I2C-bus specification) · `docs.kernel.org` · `buildroot.org/downloads/manual` ·
`docs.yoctoproject.org` · `docs.docker.com` · `www.freedesktop.org/software/systemd/man` ·
`docs.kicad.org` · `sigrok.org/wiki` · `www.wireshark.org/docs` · `mqtt.org` / `docs.oasis-open.org/mqtt` ·
`pages.cs.wisc.edu/~remzi/OSTEP` · `beej.us/guide` · `www.open-std.org/jtc1/sc22/wg14` · `isocpp.org` ·
`valgrind.org/docs` · `github.com/<org>/<repo>` for well-known open-source projects.

Canonical books (cite freely by title/chapter): K&R *The C Programming Language* 2e; Gustedt
*Modern C*; Bryant & O'Hallaron *Computer Systems: A Programmer's Perspective* 3e; Patterson &
Hennessy *Computer Organization and Design* (ARM or RISC-V ed.); Hennessy & Patterson *Computer
Architecture: A Quantitative Approach*; Arpaci-Dusseau *Operating Systems: Three Easy Pieces*;
Kerrisk *The Linux Programming Interface*; Stevens *UNIX Network Programming* / *TCP/IP
Illustrated Vol. 1*; White *Making Embedded Systems* 2e; Yiu *The Definitive Guide to ARM
Cortex-M3 and Cortex-M4 Processors* 3e; Barr *Programming Embedded Systems*; Horowitz & Hill
*The Art of Electronics* 3e; Sedra & Smith *Microelectronic Circuits*; Nilsson & Riedel
*Electric Circuits*; Harris & Harris *Digital Design and Computer Architecture*; Stroustrup
*A Tour of C++*; Meyers *Effective Modern C++*; Williams *C++ Concurrency in Action* 2e;
Love *Linux Kernel Development* 3e; Corbet et al. *Linux Device Drivers* 3e (dated but free);
Levine *Linkers and Loaders*; Kleppmann *Designing Data-Intensive Applications*; Johnson &
Graham *High-Speed Digital Design*; Simmonds *Mastering Embedded Linux Programming*;
Franklin, Powell & Emami-Naeini *Feedback Control of Dynamic Systems*.

## 10. Challenges (debugging arena, programming challenges) — `challenge.yaml`

Locations: `debugging-arena/challenges/<NNN-slug>/`, `engineering-challenges/challenges/<NNN-slug>/`.

```
<NNN-slug>/
  README.md        scenario, observable symptoms, your task, rules, how to run. NO spoilers.
  challenge.yaml   manifest (below)
  Makefile         targets: all, run (reproduce the symptom), test, clean
  src/ include/    the code the learner edits
  tests/           the verification tests (learner must not need to edit these)
  hints.md         graduated hints: `## Hint 1` (direction) … `## Hint N` (nearly the answer); ≥3
  solution/
    SOLUTION.md    root cause analysis, the fix, how to find it with the tools, prevention
    src/…          fixed files at the SAME relative paths as the files they replace
```

```yaml
id: dbg-017-uart-rx-race                 # unique; debugging: dbg-NNN-slug, programming: prog-NNN-slug
title: "The UART that drops a byte a day"
kind: debugging                          # debugging | programming | firmware | design
category: race-condition                 # debugging: segfault | memory-leak | buffer-overflow | dangling-pointer |
                                         #   use-after-free | race-condition | deadlock | stack-overflow |
                                         #   integer-overflow | bit-manipulation | state-machine | timing |
                                         #   interrupt | firmware-crash | protocol | network | corrupted-packet |
                                         #   sensor | hardware-config | build-system | linker | performance
                                         # programming: bits | pointers-memory | strings-parsing | data-structures |
                                         #   fixed-point-dsp | protocols | state-machines | concurrency |
                                         #   scheduling-timing | drivers | cpp | systems | algorithms
difficulty: 3                            # 1..5
language: c                              # c | cpp | python | make | cmake | verilog | asm
estimated_minutes: 45
tools: [gdb, tsan]                       # tools worth using; free text
summary: "A ring buffer shared between an ISR and the main loop occasionally loses data."   # no spoilers
commands:
  build: "make"
  run: "make run"                        # reproduces the symptom (optional)
  test: "make test"                      # exit 0 ONLY when the bug is fixed / the solution is correct
files:
  editable: [src/ringbuf.c]
  readonly: [tests/test_ringbuf.c, Makefile]
hints: hints.md
solution_dir: solution
verify:
  broken_must_fail: true                 # `commands.test` exits non-zero on the unmodified challenge
  solution_must_pass: true               # … and exits 0 after overlaying solution/ on the tree
  timeout_seconds: 120
requires: [gcc, make]                    # executables that must be on PATH (else the verifier SKIPs)
platforms: [linux, macos]
skills: [tb-4-05-interrupts, tb-2-07-concurrency-and-multithreading]   # chapter ids this exercises
```

Rules:

* `make test` on the untouched challenge **must fail deterministically**, and must pass after the
  files in `solution/` (everything except `SOLUTION.md`) are copied over the tree. Prove it:
  `python3 scripts/verify_challenges.py <challenge-dir>` must print `PASS`.
* The test must detect the *bug*, not the specific fix — any correct fix passes.
* The README describes symptoms the way a bug report would. It never names the root cause.
* Realistic: the bug is one a working engineer actually ships (give it a plausible history),
  buried in code that otherwise looks reasonable (80–400 lines), not a three-line toy.
* One primary bug per challenge unless the README says otherwise.
* `SOLUTION.md` shows the investigation (actual tool output from a real run), not just the diff,
  and ends with **Prevention** (coding rule, review check, test, static-analysis flag).
* Intentionally vulnerable code stays local: no listening on non-loopback interfaces.

## 11. Labs — `lab.yaml`

Locations: `firmware-labs/<NN-slug>/` (run without hardware: host or QEMU, automated tests) and
`hardware-labs/<NN-slug>/` (physical bench work, each with a simulation alternative).

```
<NN-slug>/
  README.md     objectives, prerequisites, BOM, wiring table + diagram, background, procedure,
                requirements, test procedure, expected behaviour, troubleshooting, extensions, safety
  lab.yaml
  starter/      what the learner begins from (builds; contains clearly marked TODO(lab) sites)
  solution/     reference solution (separate; full tree or overlay) + NOTES.md
  sim/          simulation assets (QEMU scripts, Wokwi diagram.json, host mocks) when applicable
```

```yaml
id: hw-lab-03-button-interrupts-debounce      # fw-lab-NN-slug or hw-lab-NN-slug
title: "Button interrupts and debouncing"
track: hardware                               # hardware | firmware
platforms: [stm32-nucleo-f446re, qemu-netduinoplus2, esp32, arduino-uno, host]
difficulty: 2
estimated_hours: 3
prerequisites: [tb-4-04-gpio, tb-4-05-interrupts]
objectives: ["Configure EXTI on a GPIO pin from the reference manual", "…"]
bom:
  - {item: "NUCLEO-F446RE", qty: 1, approx_usd: 15, ownership: to-buy}   # confirmed | unconfirmed | to-buy
simulation: {available: true, method: "host register mock + QEMU netduinoplus2"}
validation:
  physically_validated: false                 # true only with who/when in notes
  simulated: true
  notes: "Starter and solution build with arm-none-eabi-gcc 13.2; solution run under QEMU 8.2."
commands: {build: "make -C starter", test: "make -C starter test"}        # when automated
solution_dir: solution
verify: {broken_must_fail: true, solution_must_pass: true, timeout_seconds: 180}   # firmware track
requires: [arm-none-eabi-gcc, qemu-system-arm, make]
safety: ["3.3 V logic only — never connect 5 V to an STM32/ESP32 GPIO"]
```

Hardware labs always state: what was simulated, what was only compiled, and that nothing was
physically validated. Wiring is given as a pin table *and* a Mermaid or ASCII diagram. Electrical
safety notes are mandatory (logic levels, current limits, never mains).

## 12. Assessments — `assessment.yaml`

Location: `assessments/<level>/<id>/` with `README.md` (instructions, time limit, allowed
resources), `assessment.yaml`, optional `quiz.yaml` (auto-graded part), optional practical part
laid out exactly like a challenge (`challenge.yaml`, tests), and `rubric.md`. Answer keys live in
`solution/`.

```yaml
id: assess-diag-01-c-and-memory
title: "Diagnostic: C and memory"
level: diagnostic                 # diagnostic | beginner | intermediate | advanced | practical | debugging |
                                  # firmware-design | electrical | systems
domains: [c]
time_limit_minutes: 60
parts:
  - {kind: quiz, file: quiz.yaml, weight: 40}
  - {kind: practical, dir: practical, weight: 40}
  - {kind: written, file: written.md, weight: 20, rubric: rubric.md}
passing_score: 70
mastery_evidence: "Demonstrated ability only: timed, closed-AI, tests pass, rubric scored."
```

## 13. Project templates — `template.yaml`

Location: `project-templates/<name>/` with `template.yaml`, `skeleton/` (the tree to copy; file
*names and contents* may use `{{project_name}}`, `{{project_slug}}`, `{{author}}`, `{{year}}`,
`{{description}}`), and `README.md`.

```yaml
name: c-project
title: "General C project"
description: "C11, CMake, unit tests, sanitizers, clang-format/tidy, GitHub Actions"
variables:
  - {name: project_name, prompt: "Project name", default: "my-project"}
  - {name: description, prompt: "One-line description", default: ""}
post_create: ["git init -q", "echo 'Run: cmake -B build && cmake --build build && ctest --test-dir build'"]
verify: {build: "cmake -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build", test: "ctest --test-dir build --output-on-failure"}
requires: [cmake, gcc]
```

A template is done when a project generated from it builds and its tests pass with the commands
in `verify` (run it; record the result in the template README under **Verification**).

## 14. Directory READMEs

Every top-level directory has a `README.md` with: **Purpose**, **What is here** (table),
**How to use it**, **Prerequisites**, **How it connects to the rest of Engineering OS**,
**Status** (what is verified, what is not implemented, known issues).

## 15. Working rules for parallel contributors (AI agents)

**Scratch work (learned the hard way, 2026-12-23).** Never experiment in the repository. Create the
scratch directory and enter it in one guarded step - `cd "$(mktemp -d)" || exit 1` - or pass
absolute paths; a bare `cd /somewhere && ...` that fails leaves every later command writing into
the repository root. Never leave core dumps, compiler dump files or probe outputs in the tree: a
core dump contains the process environment, which can hold access tokens.

* Write only inside the paths you were assigned. Never edit root files (`README.md`,
  `MASTER_INDEX.md`, `PROGRESS.md`, `HANDOFF.md`, `CHANGELOG.md`, `Makefile`) or `docs/`.
* Do **not** run `git add`, `git commit`, or any git command that writes. The orchestrator commits.
* Do not install system packages or pip packages. If a tool is missing, record it and degrade
  gracefully (skip with an honest note).
* Use `mktemp -d` for scratch work; never write to shared `/tmp` paths with fixed names.
* Before finishing: build and run everything you wrote, run
  `python3 scripts/validate_content.py <your paths>` and, for challenges/labs,
  `python3 scripts/verify_challenges.py <your dirs>`. Fix what they report.
* Final report: what you created (paths), exactly what you ran and the result, anything
  unverified or not implemented, and any contract problem you hit. Be terse and honest.
