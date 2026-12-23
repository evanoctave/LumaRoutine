---
id: kb-procedure-firmware-release-checklist
title: "Procedure: firmware release checklist"
type: procedure
domain: embedded
tags: [procedure, release, checklist, firmware]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [release gate]
sources: [tb-4-23-firmware-testing, tb-4-16-ota-firmware-updates]
---

# Procedure: firmware release checklist

## When to use
Before any image leaves your desk: a demo, a teammate, a deployed device. A release is a binary you can identify, rebuild and replace.

## What you need
Clean clone, pinned toolchain version, target hardware, a written changelog.

Safety: if the firmware drives motors, heaters or power switches, test with a current-limited low-voltage supply and a physical way to cut power.

## Decision path
```mermaid
flowchart TD
  A["Release candidate"] --> B{"Clean build, no warnings?"}
  B -->|no| X["Fix, new candidate"]
  B -->|yes| C{"Tests pass on host and target?"}
  C -->|no| X
  C -->|yes| D{"Update and recovery work?"}
  D -->|no| X
  D -->|yes| E["Tag, archive, publish"]
```

## Steps
1. **Freeze.** `git status --porcelain` prints nothing. Set the version ([[semantic-versioning]]) and embed it with the commit hash; healthy: the running device reports both.
2. **Clean build** from a fresh clone with release flags and `-Werror`. Healthy: zero warnings. Run static analysis ([[static-analysis-tools]]).
3. **Size:** `arm-none-eabi-size app.elf`. Healthy: flash and RAM margin recorded and not shrunk unexpectedly ([[map-files]]).
4. **Tests:** host unit tests with sanitizers, then on-target tests of the release image (same optimisation level).
5. **Debug leftovers:** verbose logs, test commands, default passwords, `__BKPT`, disabled checks. Healthy: none.
6. **Faults and watchdog:** the watchdog is enabled and fed only when all monitored activities run; a forced fault logs and recovers ([[watchdog-timers]], [[defensive-firmware-programming]]).
7. **Power cycling:** repeat cold starts, brown-out, and power loss during a non-volatile write. Healthy: boots every time, data intact or safely defaulted.
8. **Soak** for a period matched to the use; log reset causes, heap minimum, stack high-water marks. Healthy: no unexplained reset, values flat.
9. **Update path:** update from the previous release, interrupt an update, and attempt a corrupted image. Healthy: the device rejects it or recovers ([[firmware-update-strategies]], [[bootloaders]]).
10. **Protection:** decide read protection and debug-port settings deliberately; some are irreversible ([[debug-port-protection]]). Sign the image if the bootloader verifies it ([[firmware-signing]]).
11. **Archive** `.elf`, `.bin`, `.map`, compiler version and checksum (`sha256sum app.bin`; macOS `shasum -a 256`). Tag: `git tag -a v1.2.0 -m "v1.2.0"`.
12. **Verify the artefact:** flash the archived binary, not your build directory, and read its version.

## Common dead ends
- Testing a debug build and shipping the release build.
- "It worked yesterday" with uncommitted changes.

## Pitfalls
- Losing the `.elf`, so field fault addresses cannot be decoded.
- Changing stored data layout without a version field or migration.

## Related
[[firmware-testing-strategies]], [[continuous-integration]], [[git-workflow]], [[reset-sources]], [[procedure-code-review-checklist]]
