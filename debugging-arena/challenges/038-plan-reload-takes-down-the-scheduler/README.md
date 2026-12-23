---
id: dbg-038-plan-reload-takes-down-the-scheduler-readme
title: "The reload that takes the scheduler with it"
type: challenge
domain: debugging
tags: [c, daemon, scheduler, pthread, gdb, stack-overflow]
difficulty: 3
updated: 2026-12-23
---

# The reload that takes the scheduler with it

## Scenario

`schedd` runs maintenance jobs in a plant. Its configuration is a plan file that can include
other plan files (`docs/plan-format.md`). The daemon reloads the plan on `SIGHUP`, on a worker
thread with a 128 KiB stack. `src/schedsim.c` does the same thing from the command line.

Ticket from the site integrator:

> Site A has run for months. Site B was commissioned last week with one plan per equipment level,
> and `schedd` dies with a segmentation fault as soon as we send `SIGHUP`. Every one of the plan
> files loads fine when we make it the root by itself, except the top few. We stay under the
> documented include limit of 16. I checked for include cycles by hand twice.

## What you observe

```text
$ make run
./build/schedsim data/site-a plant.plan
schedsim: reloading data/site-a/plant.plan on a worker with a 131072-byte stack
schedsim: reload ok: 8 jobs from 4 plans
...
./build/schedsim data/site-b plant.plan
schedsim: reloading data/site-b/plant.plan on a worker with a 131072-byte stack
make: *** [Makefile:38: run] Segmentation fault
```

`make test` ends with `10 cases, 5 failed`.

## Your task

Make the loader honour everything `docs/plan-format.md` promises on the daemon's worker thread,
including the team rule about how much of that stack it may use.

## Rules

* You may edit `src/plan.c` and `include/plan.h`.
* Do not edit the tests, the harness, the Makefile, the plan files or the format document. The
  include limit stays at 16 and the worker stack stays at 128 KiB.

## How to run

```bash
make            # build
make run        # reload both sites
make test       # exit status 0 only when the defect is fixed
make SAN=1 run  # investigation aid (run `make clean` first)
make clean
```

## What you will practise

Measuring stack consumption per call level, and budgeting a thread's stack against a documented
worst case instead of against the inputs you happen to have.
