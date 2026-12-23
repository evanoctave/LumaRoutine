---
id: kb-bisecting-regressions
title: "Bisecting regressions"
type: note
domain: debugging
tags: [debugging, git, bisect]
difficulty: 2
status: draft
prerequisites: [kb-debugging-method, kb-git-workflow]
next: [kb-minimal-reproducible-examples]
verified: false
updated: 2026-12-23
aliases: [git bisect, binary search debugging]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Bisecting regressions

A regression is something that used to work and no longer does. Bisection binary-searches the history between a known good and a known bad version until it finds the first bad commit. With $n$ commits in between, it needs about $\lceil \log_2 n \rceil$ tests: 1000 commits take about 10.

## Manual

```bash
git bisect start
git bisect bad                 # current commit fails
git bisect good v1.2           # this one worked
# build and test what git checks out, then mark it:
git bisect good                # or: git bisect bad / git bisect skip
git bisect log                 # record of decisions
git bisect reset               # return to where you were
```

## Automated

```bash
#!/usr/bin/env bash
set -uo pipefail
make clean >/dev/null
make -j4 >/dev/null || exit 125     # cannot build: skip this commit
timeout 10 make test >/dev/null || exit 1
exit 0
```

```bash
git bisect start HEAD v1.2
git bisect run ./bisect-test.sh
```

| Script exit status | Meaning to git |
|---|---|
| 0 | good |
| 1 to 127, except 125 | bad |
| 125 | skip, untestable |
| 128 and above | abort the bisection |

Keep the script outside the tracked tree (or untracked), so checkouts do not change it.

## Beyond commits

The same halving works on input files (delete half and retest), configuration options, compiler versions, optimization per source file, and hardware (swap one component at a time).

## Pitfalls

- A flaky test: one wrong verdict sends the search to an unrelated commit. Run it several times per step and call it bad on any failure; see [[heisenbugs]].
- Stale objects or submodules from the previous step. Build clean.
- Returning a build failure as "bad" instead of 125.
- Trusting the answer blindly: the commit found may only expose an older defect (for example, new code that changes memory layout). Confirm the causal chain.
- Huge squashed commits leave you with thousands of lines to search. Small commits make bisection pay off ([[commit-message-conventions]]).

## Related

- [[debugging-method]]
- [[git-workflow]]
- [[sheet-git-commands]]
- [[continuous-integration]]
- [[minimal-reproducible-examples]]
