---
id: dbg-037-hub-restarts-during-history-upload-readme
title: "The hub that restarts while sensors catch up"
type: challenge
domain: debugging
tags: [c, protocol, framing, pthread, gdb, stack-overflow]
difficulty: 2
updated: 2026-12-23
---

# The hub that restarts while sensors catch up

## Scenario

A hub collects data from several hundred sensors over TCP, one worker thread per connection with
a 64 KiB stack. The protocol is in `docs/uplink-protocol.md`. After an outage a sensor uploads the
measurements it stored meanwhile as history frames.

Hand-over note:

> Ran fine for a year. Since the switch outage on the 14th the hub restarts over and over. Live
> readings are fine until a sensor that was offline reconnects and starts uploading history.
> Not all of them: the old 3.2 sensors (1 KiB chunks) never cause it, and we have seen a 3.4
> sensor with a short backlog get through. Sensor firmware 3.4 went out in November, but there
> was no outage between then and the 14th. We raised nothing and changed nothing on the hub.

## What you observe

```text
$ make run
...
[sensor 23]   chunk 1: 40000 bytes ... archived (total 40000 bytes)
[sensor 23] done: 3 frames ok, 0 dropped
...
[sensor 31] history upload: 150000 bytes in chunks of up to 61440
[sensor 31]   chunk 1: 61440 bytes ... make: *** [Makefile:40: run] Segmentation fault
```

`make test` ends with `16 cases, 6 failed`.

## Your task

Make the hub accept every frame the protocol allows, and drop every frame it does not allow,
without exceeding the worker's stack.

## Rules

* You may edit `src/frame.c`, `src/conn.c` and their headers.
* Do not edit the tests, the harness, the Makefile or `src/hubsim.c`. The worker stack stays at
  64 KiB, and the maximum payload stays at 65535 bytes: the sensors are already in the field.

## How to run

```bash
make            # build
make run        # three sensors reconnect
make test       # exit status 0 only when the defect is fixed
make SAN=1 run  # investigation aid (run `make clean` first)
make clean
```

## What you will practise

Debugging a crash that depends on message size, reading the faulting instruction, and judging
where a buffer should live.
