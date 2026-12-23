# Solution: Two valve nodes, one address

Output captured with gcc 13.3.0 and gdb on Linux x86-64 (4 CPUs).

## 1. Investigation

`make TSAN=1 run` prints the clash and no sanitizer report, so no two threads touch memory
without synchronisation. Watch the writes to the table instead:

```console
$ gdb -batch -ex 'break commit' -ex run -ex 'print i' -ex 'print uid' -ex continue \
      -ex 'print i' -ex 'print uid' -ex 'print t->slot[0]' build/valved
Thread 2 "valved" hit Breakpoint 1, commit (uid=45514021838782465, i=0, ...) at src/lease.c:45
$1 = 0
Thread 3 "valved" hit Breakpoint 1, commit (uid=45514021838782466, i=0, ...) at src/lease.c:45
$3 = 0
$5 = {state = SLOT_LEASED, uid = 45514021838782465, renewals = 0}
```

The second thread is about to overwrite a slot that is already leased, with the same index.
It chose that index before the first thread committed, and never looked again.

## 2. Root cause

`lease_request` does check, then act:

1. lock, `find_free` says slot 0 is free, **unlock**;
2. probe the bus (100 ms);
3. lock, `commit` slot 0.

During step 2 the table still says slot 0 is free, so every other request chooses it too.
Each access is inside a critical section, but the decision and the update that depends on it
are in different ones. A mutex makes what happens inside one lock/unlock pair atomic; it says
nothing about two pairs. This is an atomicity violation without a data race, which race
detectors based on happens-before cannot report.

The unlock was added for a good reason (the latency in the field report). The table needed a
way to express "being probed" and did not get one.

## 3. The fix

A third slot state, `SLOT_PENDING`, set before the unlock. `find_free` only returns
`SLOT_FREE` slots, so reserved slots are skipped. After the probe the slot becomes
`SLOT_LEASED` or `SLOT_FOREIGN`. `lease_format` does not list pending slots. See
`src/lease.c` and `include/lease.h` here. A table whose last slot is pending answers
`LEASE_FULL`; the node retries, which the protocol already handles.

Verification: the broken tree failed `make test` 20 of 20 times, the fixed tree passed 20 of 20.

## 4. Alternatives

* **Re-check after relocking** (optimistic): if the slot is no longer free, choose again.
  `if (t->slot[i].state != SLOT_FREE) continue;` placed before the `occupied` test passes all
  tests (tried). It wastes probes: all nodes that boot together probe the same address.
* **Hold the lock across the probe:** unique, but it serialises the probes, which is the old
  latency bug. `make test` rejects it ("could not start while the first was in flight").
* The reservation assumes the probe callback always returns. With a probe that can fail or be
  cancelled, the pending slot must be released on that path.

A related case the header excludes: two concurrent requests with the same UID would reserve
two slots. If the transport could retransmit during a probe, pending slots would need the UID
and the second request would have to wait on a condition variable.

## Prevention

* **Coding rule:** after `unlock`, every value read under the lock is stale. Either re-validate
  after locking again or leave a marker in the shared state that keeps it true.
* **Review question:** for any function with two lock regions, "what can change between them?"
* **Test:** make the slow call injectable and use it to hold two requests in flight at once, as
  `tests/test_lease.c` does. Stress alone finds this far less dependably.
* **Assert:** `assert(t->slot[i].state != SLOT_LEASED)` in `commit` would have failed on the
  first simultaneous boot.
