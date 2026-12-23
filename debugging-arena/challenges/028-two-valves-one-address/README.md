---
id: dbg-028-two-valves-one-address
title: "Two valve nodes, one address"
type: challenge
domain: debugging
tags: [c, pthreads, daemon, bus, gdb]
difficulty: 3
updated: 2026-12-23
---

# Two valve nodes, one address

## Scenario

`valved` hands out short addresses to the valve actuators on a greenhouse irrigation bus.
A node announces itself with its factory UID; the server picks an address, probes the bus to
make sure nothing already answers there, and records the lease (`src/lease.c`).

Field report:

> We installed forty nodes one by one over a month and never had a problem. After last week's
> power cut, all nodes on a strip came back at once and two valves opened together whenever we
> commanded one of them. The server's table listed only one of the two. Re-commissioning them
> one at a time fixed it. A colleague ran the server under ThreadSanitizer for an afternoon
> and it reported nothing, and every function in `lease.c` takes the mutex, so we suspect the
> node firmware.
>
> One thing to keep in mind: an earlier version probed the bus while holding the table lock.
> With ten nodes booting, the last one waited a full second, the status page froze, and nodes
> timed out. That must not come back.

## What you observe

```console
$ make run
build/valved
node 00A1B2C300000001 -> address 0x10
node 00A1B2C300000002 -> address 0x10
node 00A1B2C300000003 -> address 0x10
node 00A1B2C300000004 -> address 0x10
node 00A1B2C300000005 -> address 0x10
node 00A1B2C300000006 -> address 0x10
lease table (1 leases):
  0x10  uid 00A1B2C300000006
ADDRESS CLASH ON THE BUS
```

(Which UID survives in the table varies.) `make test` fails:

```console
$ make test
test_basics
test_two_nodes_announce_together
  FAIL tests/test_lease.c:...: lease_lookup(t, r[i].uid, &a) == LEASE_OK && a == r[i].addr
  FAIL: two nodes were given address 0x10
...
```

## Your task

1. Find out how two nodes get one address even though every table access is locked.
2. Fix it: distinct nodes get distinct addresses, also when they announce simultaneously, and
   a full table is reported as `LEASE_FULL`.
3. Keep probes of different nodes able to run at the same time (see `include/lease.h`).
4. `make test` must exit with status 0.

## Rules

* You may edit `src/lease.c` and `include/lease.h` (keep the public functions).
* Do not edit `tests/`, `src/main.c` or the `Makefile`.

## How to run

```bash
make            # build build/valved
make run        # six nodes announce themselves at once
make test       # lease tests with a scripted bus
make clean
```

`make SAN=1` and `make TSAN=1` give sanitizer builds. Needs a C11 compiler with POSIX threads
(gcc or clang, Linux or macOS) and `make`.

## What you will practise

* Telling a data race from an atomicity violation, and knowing which one tools can see.
* Finding the boundaries of a critical section that an operation really needs.
* Keeping a slow operation outside a lock without losing the invariant.
