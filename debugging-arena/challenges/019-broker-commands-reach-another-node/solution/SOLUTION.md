# Solution: dbg-019, commands reach another node

## Investigation

**1. Reproduce and look at state, not at output.** `make run` shows the wrong delivery at t=170,
a minute after the last thing that changed anything (the pump's timeout at t=110). The dump
shows what is wrong at rest:

```console
$ build/brokersim -d
...
sessions (2):
  pool[14] addr 0x0133 link 0x5606d47ad018 deadline 290 tx 0
  pool[15] addr 0x0151 link 0x5606d47ad028 deadline 290 tx 4
index:
  slot[ 5] addr 0x012A -> pool[15]
  slot[ 8] addr 0x0151 -> pool[15]
  slot[23] addr 0x0133 -> pool[14]
```

(Pointer values differ from run to run.) Two addresses lead to one record. The entry for
`0x012A` points at a record that now describes `0x0151`.

**2. The sanitizer is silent.** `make SAN=1 run` produced no report. The record lives in
`broker_t::pool`, a static array: its memory is valid for the whole program. "Returned to the
pool" is a fact of this module, not of the allocator, so AddressSanitizer cannot know it.

**3. Watch the removal at the time of the timeout.**

```console
$ gdb -batch -ex 'break broker_tick if now == 110' -ex run -ex 'break index_remove' \
      -ex continue -ex bt -ex 'print s - b->pool' -ex 'print *s' -ex finish \
      -ex 'print/x b->index[5]' build/brokersim
...
Breakpoint 2, index_remove (b=0x555555559080 <broker>, s=0x555555559360 <broker+736>) at src/broker.c:68
68	    broker_index_slot_t *slot = index_lookup(b, s->addr);
#0  index_remove (b=0x555555559080 <broker>, s=0x555555559360 <broker+736>) at src/broker.c:68
#1  0x0000555555555a35 in broker_tick (b=0x555555559080 <broker>, now=110) at src/broker.c:228
#2  0x0000555555555f98 in advance_to (b=0x555555559080 <broker>, t=150, alive_a=0, alive_b=307) at src/main.c:64
#3  0x0000555555556090 in main (argc=1, argv=0x7fffffffb6d8) at src/main.c:83
$1 = 15
$2 = {addr = 0, link = 0x0, keepalive_s = 0, deadline = 0, tx_count = 0, prev = 0x0, next = 0x555555559300 <broker+640>}
broker_tick (b=0x555555559080 <broker>, now=110) at src/broker.c:229
229	            dropped++;
Value returned is $3 = false
$4 = {addr = 0x12a, state = 0x1, session = 0x555555559360}
```

The record is already all zeros when `index_remove` receives it, the function returns `false`,
and slot 5 is still `SLOT_USED` (state 1) pointing at the record.

## Root cause

`broker_tick()` calls `session_release()` and then `index_remove()`. `session_release()` clears
the record with `memset`, so `index_remove()` looks up address 0, finds nothing and returns
`false`, which the caller discards with `(void)`. The index keeps a pointer to a record that is
back on the free list. The next `broker_connect()` pops that record (the free list is LIFO), and
from then on the old address is an alias for the new node:

* a send to the old address goes to the new node's link;
* a reconnect of the old node looks like a *takeover*: the broker drops the new node's link and
  overwrites it in the shared record, although `addr` still says the new node.

The C rule at stake: a pointer's validity is about the lifetime of the object it designates.
The C language considers the pool element alive throughout, so nothing here is undefined
behaviour. The *logical* object, the session, ended, and a new one took its storage. That is a
dangling pointer inside an object pool, and it is why the sanitizer has nothing to report.

## Fix

Remove the index entry while the record still says which entry it is:

```c
(void)index_remove(b, s);
session_release(b, s);
```

`broker_disconnect()` already does it in this order, which is why clean disconnects never
failed. The corrected file is `solution/src/broker.c`.

### Alternative fixes

* One `session_destroy()` that unindexes and releases, used by every exit path. The ordering
  then exists in one place; this is the better structural repair.
* Pass the address to `index_remove(b, addr)` after saving it. Works, but the next person who
  adds an exit path can still forget the call.
* Having `index_lookup()` compare `slot->session->addr` with the requested address is **not** a
  fix: it hides the alias and leaves stale entries that fill the index until connects fail. It
  also fails when the reused record gets the same address again by another route. A generation
  counter stored in both slot and record makes stale references detectable, but the entry still
  has to be removed.

## Prevention

* Coding rule: an object is removed from every container that references it **before** it is
  scrubbed or recycled, by a single destroy function.
* Review question: "this function returns whether it found the thing; why is the result thrown
  away?" `assert(removed)` in place of `(void)` would have failed at the first timeout.
* Test: after every way an object can die (not only the orderly one), assert that it is no
  longer reachable through any lookup, then create a new object and check again.
* Invariant check in debug builds: every used index slot satisfies `slot->session->addr ==
  slot->addr`, and the number of used slots equals `active_count`.
* Pools can be made visible to AddressSanitizer by poisoning free records with
  `ASAN_POISON_MEMORY_REGION` from `<sanitizer/asan_interface.h>`; the stale record is then
  reported on its next read.
