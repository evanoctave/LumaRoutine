# Solution: The gateway that under-counts its own traffic

All output below was captured with gcc 13.3.0 on Linux x86-64 (4 CPUs). Counts and addresses
differ from run to run.

## 1. Investigation

The facts already narrow it down. One worker is exact, so the decoder, the generator and the
arithmetic are right. Four workers are short, never high, by a different amount each time. That
is the signature of updates to shared memory overwriting each other.

```console
$ make test
test_load_direct: 4 workers x 2000000 frames
  FAIL tests/test_stats.c:212: s.frames = 1666448, expected 4000000 (difference -2333552)
  FAIL tests/test_stats.c:213: s.bytes = 34343917, expected 64000000 (difference -29656083)
...
10 check(s) FAILED
```

ThreadSanitizer names the two accesses:

```console
$ make clean && make TSAN=1 && TSAN_OPTIONS=halt_on_error=1 build/gwsim 2 2000
WARNING: ThreadSanitizer: data race (pid=9486)
  Read of size 8 at 0x562b30ddc0a0 by thread T2:
    #0 gw_stats_on_frame src/gw_stats.c:34
    #1 gw_ingest src/gw_ingest.c:15
    #2 worker_main src/gw_sim.c:53
  Previous write of size 8 at 0x562b30ddc0a0 by thread T1:
    #0 gw_stats_on_frame src/gw_stats.c:40
    #1 gw_ingest src/gw_ingest.c:15
    #2 worker_main src/gw_sim.c:53
  Location is global 's_stats' of size 264 at 0x562b30ddc080
SUMMARY: ThreadSanitizer: data race src/gw_stats.c:34 in gw_stats_on_frame
```

The optimised code for that function (`objdump -d --no-show-raw-insn build/gwsim`, excerpt):

```text
    1873:  mov    (%rsi),%rcx        # load ls->frames
    ...                              # min_len / max_len tests
    189d:  add    $0x1,%rcx          # increment the private copy
    18a4:  add    %rax,0x8(%rdx)     # ls->bytes += len  (one instruction, no lock prefix)
    18a8:  mov    %rcx,(%rdx)        # store ls->frames
```

## 2. Root cause

`s_lock` exists, but only the management functions (snapshot, totals, reset, format) take it.
`gw_stats_on_frame` and `gw_stats_on_format_error`, which every receive worker calls, do not.
A mutex protects data only if **every** access takes it; here it serialises readers against each
other and nothing against the writers.

`ls->frames++` is a load, an add and a store. Two cores can both load `n`, both compute `n + 1`
and both store it: two frames, one count. The window for `frames` is wide, because the load is
done before the min/max tests and the store after them. `add %rax,0x8(%rdx)` is a single
instruction and still not atomic: without a `lock` prefix another core can write between its read
and its write. `bytes`, `crc_errors`, `min_len` and `max_len` are all exposed the same way.

In C11 terms (section 5.1.2.4) two unsynchronised accesses to one object from different threads,
at least one a write, are a data race and the behaviour is undefined. `-O0` changes the width of
the window, not the rule.

## 3. The fix

Take `s_lock` around the whole update in `gw_stats_on_frame` and around the increment in
`gw_stats_on_format_error` (see `src/gw_stats.c` here). The invalid-link branch returns before
the lock is taken, so there is no recursive locking. A row is then consistent too: a snapshot can
never show a new `frames` with an old `bytes`, which matters for a billing column.

Verification: `make test` on the broken tree failed 20 times out of 20; with the fix it passed
20 times out of 20, including the ThreadSanitizer pass, and `make run` reported
`counters match the generator`.

## 4. Alternatives

* `_Atomic` counters with `atomic_fetch_add_explicit(..., memory_order_relaxed)`: no lost
  counts. Each field is then exact on its own, but a snapshot can be taken between the `frames`
  and `bytes` updates, `min_len`/`max_len` need compare-exchange loops, and `memset` in reset
  must become per-field atomic stores.
* Per-worker counter blocks summed on read: no contention on the hot path, at the price of an
  API that knows which worker is calling. This is what high-rate network drivers do.

## Prevention

* **Coding rule:** write next to each mutex exactly which data it guards, and take it on every
  access. With clang, `-Wthread-safety` and `guarded_by` annotations check this at compile time.
* **Review question:** "Which threads call this function, and what makes each `++` or `+=` in it
  indivisible?" Ask again whenever a thread count goes from 1 to more than 1.
* **Test:** a multi-threaded load test that compares exact totals, run in CI under
  `-fsanitize=thread`.
