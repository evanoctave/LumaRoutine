---
id: kb-post-mortem-writing
title: "Post-mortem writing"
type: note
domain: debugging
tags: [debugging, post-mortem, writing]
difficulty: 2
status: draft
prerequisites: [kb-debugging-method]
next: [kb-blameless-post-mortems]
verified: false
updated: 2026-12-23
aliases: [incident write-up, root cause analysis]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Post-mortem writing

A post-mortem is a short written account of a failure: what happened, why the system allowed it, how it was found, and what will change. Write one after any bug that cost more than a few hours, damaged hardware, lost data or reached a user. Its readers are you in two years. The team-culture side is in [[blameless-post-mortems]]; this note is the document.

## Skeleton

```markdown
# <symptom> (date)

## Summary
Three sentences: impact, cause, fix.

## Impact
What failed, for whom, for how long.

## Timeline
Time, observation or action. Include wrong turns.

## Root cause
The causal chain from defect to failure.

## Detection
How it was noticed; why not earlier.

## Fix
The change, and the evidence it works.

## Actions
| Action | Type (prevent / detect / recover) | Done when |

## Lessons
The technique or assumption to remember.
```

## Root cause as a chain

Ask "why was that possible?" until you reach something you can change.

```text
Device resets every few hours
 <- watchdog expired
 <- main loop blocked on a bus read
 <- wait loop had no timeout
 <- driver review never asked "what if the device stops answering?"
```

Fix both the line (timeout) and the gap (review checklist item, fault-injection test). There is often more than one contributing cause; list them all.

## Good actions

Concrete, checkable, and preferably mechanical: a test, a `static_assert`, a warning flag, an assertion with logging. "Be more careful" is not an action.

## Pitfalls

- Writing it weeks later, from memory. Keep notes while debugging ([[lab-notebook-template]]).
- Stopping at "human error" or the faulty line.
- Hiding the false hypotheses: they show where your tools or understanding misled you.
- Claiming the fix is verified without saying what was run, and on what.
- Including secrets or personal data in logs pasted into the report.
- A long list of actions nobody will do. Pick the few that matter.

## Related

- [[blameless-post-mortems]]
- [[debugging-method]]
- [[minimal-reproducible-examples]]
- [[decision-log-template]]
- [[defensive-firmware-programming]]
