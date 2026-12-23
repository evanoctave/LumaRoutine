---
id: ip-mock-06-cpp-systems
title: "C++ for systems"
type: guide
domain: career
tags: [interview, mock-interview, language-assessment]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# C++ for systems

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Lifetime, ownership, cost and threads in modern C++, ending in an RAII wrapper.

Format: language assessment. Length: 60 minutes. Source of truth: [mock-06-cpp-systems.yaml](mock-06-cpp-systems.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-2-02-raii-and-resource-management`, `tb-2-03-move-semantics-and-value-categories`, `tb-2-05-stl-containers-and-algorithms`, `tb-2-07-concurrency-and-multithreading`.

## Candidate brief

One hour. C++20 is allowed. Explain what each feature costs at run time.

## Interviewer setup

Push on lifetime questions: who destroys this, and when?

## Script

### Lifetime and ownership (minute 0 to 20)

Say: "Start with resources."

**q1** (`cpp`)

What is RAII, and why does it matter more in the presence of early returns and exceptions?

Strong answer shows:

- Resource tied to object lifetime; destructor releases on every exit path
- Gives examples beyond memory: locks, file descriptors, interrupt masks

Probes:

- When does a destructor not run?

**q2** (`cpp`)

Explain the rule of zero and the rule of five.

Strong answer shows:

- Prefer members that manage themselves so no special members are written
- If you manage a resource, define or delete destructor, copy and move operations

Probes:

- What does the compiler stop generating when you declare a destructor?

**q3** (`cpp`)

What does std::move do? What may you do with the moved-from object?

Strong answer shows:

- It is a cast to an rvalue; moving happens in the chosen constructor or assignment
- Moved-from standard objects are valid but unspecified: destroy or assign

Probes:

- Why mark a move constructor noexcept?

**q4** (`cpp`)

A function returns std::string_view pointing into a local std::string. What happens?

Strong answer shows:

- Dangling view; undefined behaviour on use
- A view owns nothing, so the source must outlive it

Probes:

- Name another way to get a dangling reference with std::vector.

### Cost and polymorphism (minute 20 to 30)

Say: "Now cost."

**q5** (`cpp`)

How is a virtual call typically implemented, and when would you avoid it in firmware?

Strong answer shows:

- Per-object pointer to a table of function pointers (implementation detail, not required by the standard)
- Indirect call blocks inlining; alternatives are templates or a static interface
- Base class with virtual functions needs a virtual destructor if deleted through it

Probes:

- Which C++ features would you ban on a small target, and why?

### Concurrency (minute 30 to 40)

Say: "Two threads."

**q6** (`cpp`)

One thread writes a payload then sets a bool flag; another spins on the flag then reads the payload. What is wrong and how do you fix it?

Strong answer shows:

- Data race, undefined behaviour; volatile does not fix it
- std::atomic with release store and acquire load, or a mutex with a condition variable

Probes:

- What would relaxed ordering break here?

### Coding (minute 40 to 55)

Say: "Write a class that owns a POSIX file descriptor."

**q7** (`cpp`)

Write class Fd: takes ownership of an int descriptor, closes it once, movable, not copyable.

Strong answer shows:

- Sentinel -1, destructor closes only if valid
- Deleted copy operations; noexcept move that leaves the source empty; self-move handled
- Explicit constructor, get and release

Probes:

- What do you do if close fails?
- Would std::unique_ptr with a deleter work here?

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q8** (`cpp`, bank id `iq-tb-1-01-c-foundations-and-build-process-10`)

You know C++. What changes when you write C?

Strong answer shows:

- No destructors, so cleanup is explicit; no overloads or containers; different conversion rules

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Lifetime and ownership | 35 | Always knows who destroys what | Raw new and delete without a plan | |
| Cost awareness | 20 | Explains mechanism and cost | Folklore | |
| Concurrency | 20 | Names the data race and the ordering | Suggests volatile | |
| Coding | 25 | Correct special members | Double close possible | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Compile Fd and write a test that moves it into a vector; did anything close twice?
- Which special member rule did you have to guess?
- Chapter or lab to revisit, with a date:
