---
id: dbg-009-gateway-memory-since-monday-readme
title: "The gateway that has been growing since Monday"
type: challenge
domain: debugging
tags: [memory-leak, heap, publish-subscribe, telemetry, gdb, watchpoints, c]
difficulty: 4
status: draft
verified: "broken tree: make test fails, make run shows steady growth; with solution/ applied make test passes (gcc 13.3 and clang 18.1, and SAN=1, Linux x86-64). Simulated traffic only; not run on macOS."
updated: 2026-12-23
---

# The gateway that has been growing since Monday

## Scenario

A small Linux box at a plant runs the telemetry gateway. Field drivers publish readings into
it; local clients (the historian, an alarm panel, a wall display, dashboards) subscribe with
MQTT-style topic filters. You have taken over the broker core from a colleague.

Hand-over note:

> Ran for months at a flat memory footprint. On Monday the line-1 overview dashboard was put
> on the control-room screen. Since then the gateway's RSS climbs all day, and the watchdog
> restarts it roughly twice a week. No crashes, no lost readings, the dashboard looks right.
> We restarted the dashboard: the memory did not come back. The dashboard vendor says they are
> only a client. I checked that disconnect empties the client's queue, and it does.

The public contract is `include/broker.h`. It builds and runs on your PC.

## What you observe

`make run` replays ten minutes of traffic, one publish round per second:

```
$ make run
minute  dashboard  delivered-to-dashboard  live-blocks  live-bytes
     1          -                       0           11        3065
     2          -                       0           11        3065
     3          -                       0           11        3065
     4          -                       0           11        3065
     5  connected                     244           74        6415
     6  connected                     486          134        9475
     7  connected                     729          194       12535
     8  connected                     971          254       15595
     9  connected                    1215          314       18655
    10  connected                    1458          374       21715
after shutdown: 360 block(s) still allocated
```

`make test` ends with a failure count and exit status 2.

## Your task

Find which blocks are never released and why, and repair it so that `make test` exits 0.
Clients must still receive every matching message, and receive it once.

## Rules

- You may edit the files in `src/`.
- Do not edit `tests/`, `kit/`, `tools/`, `include/` or the `Makefile`.
- No help from an AI. `hints.md` exists; open one hint at a time.
- `solution/` is for afterwards.

## How to run

```
make                          # build into build/
make run                      # replay the traffic
make test                     # exit status 0 only when the defect is fixed
make clean
make clean && make SAN=1 test # AddressSanitizer + UBSan build
```

Host only (Linux or macOS, gcc or clang). Memory comes from `kit/memtrack.h`, a counting
wrapper around the C heap. Read that header first: it can list the live blocks and stop in a
debugger when a particular one is allocated.

## What you will practise

- Reasoning about ownership in reference-counted code: who holds each reference, and where it
  is given back.
- Picking one leaked object out of thousands of allocations.
- Using a hardware watchpoint to record the whole life of a reference count.
- Turning "it started on Monday" into a minimal reproduction.
