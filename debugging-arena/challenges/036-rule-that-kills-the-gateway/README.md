---
id: dbg-036-rule-that-kills-the-gateway-readme
title: "The rule that takes the gateway down"
type: challenge
domain: debugging
tags: [c, parser, pthread, gdb, stack-overflow]
difficulty: 1
updated: 2026-12-23
---

# The rule that takes the gateway down

## Scenario

A telemetry gateway lets each subscriber send a filter rule such as
`temp > 300 && (hum < 200 || !(batt >= 3300))`. The gateway compiles the rule into a small
expression tree and evaluates it against every sample. Subscriptions are handled by worker
threads with 64 KiB stacks, so that several hundred fit in the memory budget.

Report filed by the on-call engineer:

> Gateway restarted three times on Tuesday evening. No log line, only "segmentation fault" from
> the supervisor. All three restarts follow a SUBSCRIBE from the same test tenant, whose rule
> generator had a release that day. I captured the rules it sent into `data/incident-rules.txt`.
> The fifth one is huge and looks like garbage, but the gateway is supposed to refuse garbage:
> that is what the status codes are for. The malformed-rule unit tests all pass.

## What you observe

```text
$ make run
./build/gwsim data/incident-rules.txt
rule 1 (10 bytes): accepted, matches 1 of 3 samples
rule 2 (24 bytes): accepted, matches 2 of 3 samples
rule 3 (46 bytes): accepted, matches 1 of 3 samples
rule 4 (11 bytes): refused: syntax error at offset 6
rule 5 (6010 bytes): make: *** [Makefile:37: run] Segmentation fault
```

`make test` runs every case on a 64 KiB thread and reports each one. It ends with
`24 cases, 12 failed`, the failures reading `worker process killed by SIGSEGV`.

## Your task

Find out why the process dies and fix it. Every byte string that arrives must produce either a
compiled rule or a status code. Rules that people and rule generators realistically write
(the tests use up to 24 redundant pairs of parentheses) must keep working.

## Rules

* You may edit `src/filter.c` and `include/filter.h`.
* Do not edit the tests, the harness, the Makefile or the data file. The worker stack size is
  part of the product's memory budget and stays at 64 KiB.

## How to run

```bash
make            # build
make run        # replay the incident
make test       # exit status 0 only when the defect is fixed
make SAN=1 run  # investigation aid: AddressSanitizer + UBSan (run `make clean` first)
make clean
```

## What you will practise

Reading a very long backtrace, relating a faulting address to a thread's memory map, and
deciding what a program that accepts untrusted text must guarantee.
