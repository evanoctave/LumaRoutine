---
id: dbg-019-broker-commands-reach-another-node-readme
title: "Commands for one field node arrive at a different one"
type: challenge
domain: debugging
tags: [c, networking, sessions, hash-table, object-pool, gdb]
difficulty: 4
updated: 2026-12-23
---

# Commands for one field node arrive at a different one

## Scenario

A small daemon relays operator commands to field nodes (pumps, level sensors, door contacts).
Each node keeps one connection open and pings every 20 seconds. `src/broker.c` is the session
table: who is connected, on which connection, and until when. There is no heap use; sessions
come from a fixed pool.

Incident note from the Hall 2 operator, copied into the ticket:

> The dosing pump lost power for a few minutes. While it was off I sent it "pump=off". The
> command did not come back as "not connected"; the *door sensor* logged that it had received
> it. When the pump came back, the door sensor was disconnected, and after that its commands
> were going to the pump.

What the on-call engineer added:

> It does not happen when nodes disconnect cleanly; I tried that twenty times. I replayed the
> event sequence from the log in a harness (`make run`) and it reproduces every time. The
> address lookup and the pool both look reasonable to me. I ran the harness with
> AddressSanitizer (`make SAN=1 run`): no report.

## What you observe

```console
$ make run
t=0    node 0x012A connects on link 1 (keepalive 60 s): ok
t=0    node 0x0133 connects on link 2 (keepalive 60 s): ok
t=0    operator: "pump=on" -> node 0x012A
t=0      command "pump=on" for node 0x012A sent on link 1 (opened by node 0x012A)
t=110    broker closes link 1 (opened by node 0x012A): keepalive timeout of session 0x012A
t=150  node 0x0151 connects on link 3 (keepalive 60 s): ok
t=170  operator: "pump=off" -> node 0x012A
t=170    command "pump=off" for node 0x012A sent on link 3 (opened by node 0x0151)   <-- WRONG NODE
t=170  operator: "led=green" -> node 0x0151
t=170    command "led=green" for node 0x0151 sent on link 3 (opened by node 0x0151)
t=200    broker closes link 3 (opened by node 0x0151): takeover of session 0x012A
t=200  node 0x012A connects on link 4 (keepalive 60 s): ok
t=200  operator: "led=red" -> node 0x0151
t=200    command "led=red" for node 0x0151 sent on link 4 (opened by node 0x012A)   <-- WRONG NODE
t=200  operator: "pump=on" -> node 0x012A
t=200    command "pump=on" for node 0x012A sent on link 4 (opened by node 0x012A)

2 session(s) at t=200
```

`build/brokersim -d` prints the broker's internal tables after the same replay.

```console
$ make test
...
4 test(s) failed
```

## Your task

Find why the broker sends to the wrong connection, and fix the cause so that `make test` passes.

## Rules

* You may edit `src/broker.c` and `include/broker.h`.
* Do not edit `tests/`, `Makefile` or `src/main.c`.
* The public functions keep their documented behaviour.

## How to run

```sh
make            # build build/brokersim
make run        # replay the incident
make test       # unit tests; exit status 0 when fixed
make SAN=1 test # the same with AddressSanitizer and UBSan (run make clean first)
make clean
```

## What you will practise

* Working backwards from a wrong output to the moment the state first became wrong.
* Using breakpoints, `finish` and return values to check what a function really did.
* Deciding what a tool that reports nothing does and does not tell you.
