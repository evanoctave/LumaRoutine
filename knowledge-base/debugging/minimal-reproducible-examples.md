---
id: kb-minimal-reproducible-examples
title: "Minimal reproducible examples"
type: note
domain: debugging
tags: [debugging, reproduction, bug-report]
difficulty: 1
status: draft
prerequisites: [kb-debugging-method]
next: [kb-post-mortem-writing]
verified: false
updated: 2026-12-23
aliases: [MRE, reduced test case]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Minimal reproducible examples

A minimal reproducible example (MRE) is the smallest complete program, input and set of steps that still shows the failure. Building one is often the fastest way to find the cause, and it is what makes a question to a forum, maintainer or future you answerable.

- **Minimal**: removing anything else makes the failure disappear.
- **Complete**: someone can build and run it with nothing from your project.
- **Reproducible**: it fails the same way every time, or at a stated rate.

## Reduce

1. Copy the project; never cut down the original.
2. Delete half of what remains. Still fails? Keep the deletion. Otherwise restore it and delete the other half.
3. Replace real dependencies with constants: sensor reading, network packet, clock.
4. Move firmware logic to a host program if the failure survives the move. If it does not, that itself is a finding (timing, width of `int`, hardware).
5. Stop when every remaining line is needed.

## What to include

```text
Summary:    one sentence, symptom not theory
Environment: OS, compiler and version, flags, board or QEMU machine
Build:      exact commands
Run:        exact commands and input
Expected:   ...
Actual:     verbatim output, exit status
Frequency:  10/10, or 3/1000
Tried:      what you changed and what happened
```

For hardware problems add a schematic of the relevant part, supply voltages, and an analyzer or oscilloscope capture.

## Keep it

Turn the example into a regression test in the same commit as the fix, and check that it fails without the fix.

## Pitfalls

- Retyping code or errors from memory. Paste them, and run the reduced version before sending it.
- Reducing until a **different** failure appears and chasing that one. Check the message stays the same.
- Removing the "irrelevant" warning flags or optimization level that the bug depends on.
- Pasting a screenshot of text.
- Including credentials, keys, private hostnames or code you are not allowed to share.
- Describing your guess ("the compiler is broken") instead of the observation.

## Related

- [[debugging-method]]
- [[bisecting-regressions]]
- [[testing-pyramid]]
- [[technical-writing-for-engineers]]
- [[post-mortem-writing]]
