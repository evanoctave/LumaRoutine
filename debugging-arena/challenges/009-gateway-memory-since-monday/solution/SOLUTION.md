# Solution -- The gateway that has been growing since Monday

All output below was captured on Linux x86-64 (gcc 13.3, gdb 15.1, valgrind 3.22). Addresses
differ on your machine; some long argument lists are cut short with `...`.

## 1. Count before reading

`make run` is flat until the dashboard connects, then grows by 60 blocks per minute: one per
second. Each second the replay publishes six readings; only one kind of them can account for
exactly one block per second, so the leak is selective, not "every publish".

The note says disconnect empties the queue. It does: `release_client()` pops everything. The
lost blocks are not in any queue, so restarting the dashboard cannot bring them back.

## 2. Look at what accumulates

```
(gdb) break broker_destroy
(gdb) run
(gdb) call (void)mt_dump_live(stdout)
(gdb) call (int)fflush(0)
memtrack: 374 live block(s), 21715 byte(s)
  #1         2176 bytes  "..........UUUU..@......."...
  #2          512 bytes  "........................"...
  #3            8 bytes  "plant/#."
  ...
  #1485        51 bytes  "........................"...
  #1494        51 bytes  "........................"...
  #1500        51 bytes  "........................"...
```

Equal-sized blocks, six allocations apart: once per publish round. Valgrind agrees on the
origin and no more than that:

```
==25481== 35,640 bytes in 360 blocks are definitely lost in loss record 1 of 1
==25481==    by 0x10AE29: mt_malloc (memtrack.c:153)
==25481==    by 0x10A6C7: msg_create (msg.c:14)
==25481==    by 0x10A0A5: broker_publish (broker.c:198)
==25481==    by 0x109546: publish (replay.c:44)
```

Every message is allocated there, including the thousands that are freed correctly. The
allocation site is not the information we need; the reference history is.

## 3. Follow one message through its life

```
$ MT_BREAK_SERIAL=1485 gdb ./build/replay
(gdb) break mt_breakpoint
(gdb) run
(gdb) frame 2
(gdb) finish                 # back in msg_create
(gdb) next                   # ... until the fields are filled in
(gdb) print *msg
$2 = {refs = 1, topic_len = 23, payload_len = 3, data = 0x55555555d458 "plant/line1/temperature"}
(gdb) watch -l msg->refs
(gdb) commands
> silent
> bt 4
> continue
> end
(gdb) continue
```

Condensed, in order (all addresses of `client` and `q` as printed):

| # | Change | Where | Who |
|---|--------|-------|-----|
| 1 | 1 -> 2 | `route`, broker.c:187 | client `...b2d0` (id 0, historian) |
| 2 | 2 -> 3 | `route`, broker.c:187 | client `...b3c0` (id 2, wall display) |
| 3 | 3 -> 4 | `route`, broker.c:187 | client `...b438` (id 3, dashboard) |
| 4 | 4 -> 5 | `route`, broker.c:187 | client `...b438` (id 3, dashboard) **again** |
| 5 | 5 -> 4 | `broker_publish`, broker.c:208 | publisher's own reference |
| 6 | 4 -> 3 | `outq_pop` from `broker_poll` | id 0 |
| 7 | 3 -> 2 | `outq_pop` from `broker_poll` | id 2 |
| 8 | 2 -> 1 | `outq_pop` from `broker_poll` | id 3 |

The program ends with one reference that nobody holds. The dashboard took two and returned
one: it has two filters, `plant/+/temperature` and `plant/line1/#`, and both match this topic.
That is exactly why only line-1 temperatures (one per second) leak.

## 4. Root cause

`outq.h` states the ownership rule: `outq_offer()` takes over the caller's reference,
"whatever the result". The duplicate branch in `outq.c` returns without queueing the pointer
and without releasing the reference. No slot records it, so no `outq_pop()` will ever give it
back. Reference counting frees an object only when every increment has exactly one matching
decrement; one path that consumes a reference and forgets it keeps the object alive for good.

The wall display has overlapping filters too and is not affected: a "latest only" queue goes
through the replace branch, which releases the old pointer (here the same message) and stores
the new one, so the count balances.

The historian and alarm panel never had overlapping filters, so the duplicate branch had not
run in production until Monday.

## 5. The fix

Release the reference in the duplicate branch (`solution/src/outq.c`). That keeps the
contract true for all four results, so both callers, `route()` and `send_retained()`, are
correct without change.

Alternatives:

- Change the contract: `outq_offer()` references the message itself only when it stores it,
  and callers never call `msg_ref()` for it. A good design ("whoever stores a pointer takes
  the reference"), but it changes a public header and every caller.
- Stop `route()` after the first matching filter (`break`). This is **not enough** alone:
  `send_retained()` also reaches the duplicate branch when a second filter matches the
  retained message just queued, and `test_retained` still reports one block.

## 6. Prevention

- **Ownership rule:** write down, on every function that receives a counted pointer, whether
  it borrows or consumes, and make "consumes" unconditional.
- **Review question:** for each `return` in a consuming function, "where did the reference
  go?" Early returns added later are where this breaks.
- **Test:** publish through every subscription shape (none, one, overlapping, latest-only) and
  assert the live-block count returns to its idle value once all queues are empty.
- **Assertion:** in debug builds, assert at `broker_destroy()` that the live-message count is
  zero; the leak would have shown in the first test with two filters.
- **Tooling:** AddressSanitizer/LeakSanitizer in CI finds it only if a test exercises
  overlapping filters. No compiler warning covers reference-count balance.
