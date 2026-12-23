# Solution -- The trace recorder that never recovers

All output below was captured on Linux x86-64 (gcc 13.3, gdb 15.1, valgrind 3.22). Addresses
and process ids will differ on your machine.

## 1. Read the symptom

The `heap used` column of `make run` never comes down after capture 3, and the sample at which
a capture dies halves each time: 8193, 4097, 2049, 1025, 513, 257, 1. An idle recorder should
hold at most `TRACE_IDLE_CAPACITY` samples (1024 x 16 bytes). So the failed capture left
memory behind, and every later capture has less heap to grow into.

The colleague's flat bench measurement is real and irrelevant: it never took the failure path.

## 2. Ask what is still allocated

Stop in `trace_destroy`, let it return, dump the live blocks:

```
(gdb) break trace_destroy
(gdb) run
(gdb) finish
(gdb) call (void)mt_dump_live(stdout)
(gdb) call (int)fflush(0)
memtrack: 6 live block(s), 258048 byte(s)
  #15      131072 bytes  "........................"...
  #20       65536 bytes  "........................"...
  #24       32768 bytes  "........................"...
  #27       16384 bytes  "........................"...
  #29        8192 bytes  "........................"...
  #30        4096 bytes  "........................"...
```

The recorder is gone and six blocks survive it. All are powers of two times 16 bytes, i.e.
working buffers from the doubling in `reserve()`, one for each capture that died.

## 3. Watch one failure

The first capture dies when the capacity is about to become 16384:

```
(gdb) break trace.c:77 if capacity == 16384
(gdb) run 50000
Breakpoint 1, reserve (rec=0x55555555a2d0, samples=8193) at src/trace.c:77
77	    rec->buf = mt_realloc(rec->buf, capacity * sizeof *rec->buf);
(gdb) print rec->buf
$1 = (trace_sample_t *) 0x7ffff7f8a040
(gdb) print mt_live_bytes()
$2 = 131120
(gdb) next
78	    if (rec->buf == NULL) {
(gdb) print rec->buf
$3 = (trace_sample_t *) 0x0
(gdb) print mt_live_blocks()
$4 = 2
(gdb) print mt_live_bytes()
$5 = 131120
```

Before the call, `rec->buf` is the only copy of the address of a 131072-byte block. After the
call the block is still allocated (2 blocks, 131120 bytes: the recorder and the buffer) and
`rec->buf` is zero. Nothing can free it any more.

Valgrind says the same about the whole session (`valgrind --leak-check=full
build/scope_session`; the second of its two loss records is shown). LeakSanitizer in a
`make SAN=1` build reports the same total, 258336 bytes in 6 allocations:

```
==8909== 254,192 bytes in 5 blocks are definitely lost in loss record 2 of 2
==8909==    at 0x4846828: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==8909==    by 0x109F71: mt_malloc (memtrack.c:153)
==8909==    by 0x10A073: mt_realloc (memtrack.c:185)
==8909==    by 0x10975E: reserve (trace.c:77)
==8909==    by 0x10986B: trace_push (trace.c:108)
==8909==    by 0x10937A: run_capture (scope_session.c:36)
==8909==    by 0x1095C2: main (scope_session.c:75)
==8909== 
==8909== LEAK SUMMARY:
==8909==    definitely lost: 258,336 bytes in 6 blocks
```

Note what these tools show: where the lost block was **allocated**. The line that lost it is
found by reasoning (or by step 3), not printed by the tool.

## 4. Root cause

`realloc` (C11 7.22.3.5) frees the old object only when it succeeds. When it fails it returns
a null pointer and the old object is left unchanged and still allocated. The statement

```c
rec->buf = mt_realloc(rec->buf, ...);
```

overwrites the only pointer to the old object with the null return value. The code then sets
`capacity = 0`, which makes the state look tidy ("no buffer") and hides the loss from every
later consistency check.

## 5. The fix

Assign the result to a temporary and commit it only on success (`solution/src/trace.c`). On
failure `rec->buf` and `rec->capacity` stay as they were, so the recorder still owns a valid
buffer, which the next capture reuses.

One remaining wrinkle: after a failed growth the recorder keeps a 128 KiB buffer while idle,
more than the header's idle capacity suggests. Alternatives:

- **Free on failure:** `mt_free(rec->buf); rec->buf = NULL; rec->capacity = 0;`. Also correct;
  it returns the memory to the event log at once. The tests accept it.
- **Trim on failure:** call `trim_idle_buffer()` in the failure branch of `trace_push`. Keeps a
  small buffer and gives the rest back.
- **Fixed or segmented buffer:** allocate the maximum once, or chain fixed-size chunks. No
  `realloc`, no copy, predictable timing in a control loop.

Not a fix: a bigger heap (only delays it), or forbidding long captures in the PC tool (any
other allocation failure still loses a block).

## 6. Prevention

- **Coding rule:** never write `p = realloc(p, n)`. Always through a temporary.
- **Review question:** "for each allocation, what does the state look like if it returns NULL,
  and who still holds the old block?"
- **Test:** fail every allocation in turn and assert the live count returns to baseline
  (`test_every_single_allocation_failure`), and exhaust the heap repeatedly, checking that
  round 5 accepts as much as round 1.
- **Static analysis:** cppcheck's `memleakOnRealloc` check targets exactly this pattern
  (cppcheck was not run here: unverified on this file). `-Wall -Wextra` does not warn about it.
