---
id: kb-debugging-method
title: "Debugging method"
type: note
domain: debugging
tags: [debugging, method]
difficulty: 1
status: draft
prerequisites: []
next: [kb-minimal-reproducible-examples, kb-bisecting-regressions]
verified: false
updated: 2026-12-23
aliases: [scientific debugging]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Debugging method

Debugging is a search for the first point where the system's actual state differs from what you believe it is. You find it by stating a hypothesis that predicts an observation, making that observation, and discarding the hypothesis if the prediction fails. Changing code until the symptom disappears is not debugging: you cannot tell whether the defect is gone or only hidden.

Three words to keep apart: a **defect** is the wrong line or wire; an **error** is the wrong internal state it creates; a **failure** is the visible symptom. They can be far apart in time and in code.

## The loop

| Step | Do | Done when |
|---|---|---|
| 1. Reproduce | Fix inputs, build, hardware, power source | You can trigger it on demand, or know its rate |
| 2. Describe | Write expected and actual behaviour, verbatim messages | Someone else could recognize the failure |
| 3. Localize | Halve the search space: layer, module, commit, input | One function, signal or transaction is suspect |
| 4. Hypothesize | "If X, then measuring Y shows Z" | The statement can be proved false |
| 5. Test | Change one variable, observe | Hypothesis kept or discarded |
| 6. Fix and confirm | Remove the fix, see the failure return, restore it | You can explain the whole causal chain |
| 7. Guard | Add a test, assertion or warning flag | The same defect cannot return silently |

## Keep a log

One line per experiment: time, what changed, what was predicted, what happened. See [[lab-notebook-template]]. After an hour without progress, reread the log and list the assumptions you have never checked: is the running binary the one you built, is the board powered correctly, is the clock what the code thinks it is?

## Choosing the instrument

- Crash with a location: [[reading-a-stack-trace]], [[core-dumps]].
- A variable changes and you do not know who writes it: [[gdb-watchpoints-and-breakpoints]].
- Timing matters: [[logic-analyzer-basics]], [[printf-debugging-and-logging]].
- It worked last week: [[bisecting-regressions]].

## Pitfalls

- Changing several things at once, so the result proves nothing.
- Treating "I cannot reproduce it any more" as fixed. See [[heisenbugs]].
- Reading only the last error line. The first compiler or sanitizer report is usually the cause.
- Blaming the compiler or the silicon before checking your code against [[undefined-behavior]] and the errata sheet.
- Debugging a stale build or a firmware image that was never flashed. Print a version string at startup.

## Related

- [[minimal-reproducible-examples]]
- [[bisecting-regressions]]
- [[heisenbugs]]
- [[post-mortem-writing]]
- [[design-for-test-and-bring-up]]
