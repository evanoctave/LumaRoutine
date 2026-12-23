# Solution — The kiln controller that resets mid-firing

**Root cause in one sentence:** `cmd_parse()` returns `CMD_ERR_CHECKSUM` with a bare `return`
after the command object and three of its strings have been allocated, so every well-formed
sentence with a wrong checksum leaks four heap blocks.

Everything below was run on Linux x86-64 with gcc 13.3, gdb 15.1 and Valgrind 3.22; outputs
are pasted from those runs. Nothing was run on kiln hardware.

## 1. Investigation

### 1.1 Make the symptom depend on something

The bench never fails and the plant does; the only stated difference is line noise. The
simulator has a knob for exactly that, so turn it and keep everything else fixed (3 simulated
hours each, last table row shown):

```
$ build/firing_sim 3 0   | tail -2
    3     54000         0        0        2      152
firing completed
$ build/firing_sim 3 50  | tail -2
    3     54000       257        0      730     8524
firing completed
$ build/firing_sim 3 100 | tail -2
    3     54000       531        0     1530    17724
firing completed
```

Same number of lines, same hours: the heap is flat at 2 blocks with no damage, and grows with
the number of *rejected* lines. (730 − 2) / 257 = 2.83 blocks per rejected line and
(1530 − 2) / 531 = 2.88. So: the leak is on a rejection path, and it is not "every rejected
line" — a whole number per line would be expected then. Something like 70 % of rejections,
each losing several blocks.

That also answers task 3 already: the bench has a quiet line, a quiet line has no rejected
sentences, and the leak needs a rejected sentence. 72 hours of a test that never enters the
faulty path prove nothing about it.

### 1.2 What are the surviving blocks?

`memtrack` can list live blocks. The test program is a convenient host: stop when it is about
to print its summary and ask for the list.

```
$ gdb -q -batch -ex 'break check_report' -ex run -ex 'call mt_dump_live(stdout)' build/test_link
...
memtrack: 828 live block(s), 9440 byte(s)
  #49          32 bytes  "0.UUUU..p.UUUU....UUUU.."...
  #50           3 bytes  "Z2."
  #51           9 bytes  "setpoint."
  #53           2 bytes  "C."
  #54          32 bytes  "..UUUU....UUUU....UUUU.."...
  #55           3 bytes  "Z3."
  #56           5 bytes  "hold."
  #58           4 bytes  "min."
  #98          32 bytes  "..UUUU....UUUU..`.UUUU.."...
  ...
```

The blocks come in groups of four: a 32-byte block full of pointers (`sizeof(kiln_cmd_t)` is
32 on this machine: three pointers and an `int32_t`, padded), then a zone, a parameter and a
unit string. The serial numbers have a hole in each group (#52, #57): one block was allocated
between `param` and `unit` and freed again — that is `value_text`. So each lost object is a
command that was decoded **completely**, all four fields, and then abandoned. 828 / 4 = 207
abandoned commands in the whole test run.

### 1.3 A leak checker's view (Linux only, optional)

```
$ valgrind --leak-check=full --num-callers=6 build/firing_sim 1 50
...
==2563== 16,422 (5,520 direct, 10,902 indirect) bytes in 69 blocks are definitely lost in loss record 4 of 4
==2563==    at 0x4846828: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==2563==    by 0x10A64B: mt_malloc (memtrack.c:153)
==2563==    by 0x10A6D1: mt_calloc (memtrack.c:167)
==2563==    by 0x109D8E: cmd_parse (cmd.c:150)
==2563==    by 0x10A0FF: link_receive_line (link.c:64)
==2563==    by 0x1096FC: main (firing_sim.c:72)
==2563==
==2563== LEAK SUMMARY:
==2563==    definitely lost: 5,520 bytes in 69 blocks
==2563==    indirectly lost: 10,902 bytes in 207 blocks
```

(valgrind counts the header that memtrack puts in front of each block, hence 80 bytes per
object instead of 32.) 69 objects "definitely lost", each holding 3 "indirectly lost"
strings — the same groups of four. In that one simulated hour 105 lines were rejected and 69
objects were lost: 66 %, consistent with 1.1.

`make clean && make SAN=1 && build/firing_sim 1 50` prints the same story from
LeakSanitizer: `Direct leak of 5520 byte(s) in 69 object(s)` allocated in
`cmd_parse src/cmd.c:150`, plus three indirect leaks from `take_field src/cmd.c:55`.

Both tools name line 150, the `mt_calloc()` of the command. That is where the block was
**allocated**. A leak has no "line where it happened"; the tools can only tell you which
allocation never met its `free`. Finding the path on which the `free` is missing is still
your job.

### 1.4 Which path?

The first lost block in the test run has serial 49. Stop at that allocation and see how the
call that made it ends:

```
$ gdb -q build/test_link
(gdb) set env MT_BREAK_SERIAL=49
(gdb) break mt_breakpoint
(gdb) run
Breakpoint 1, mt_breakpoint () at kit/memtrack.c:65
(gdb) bt
#0  mt_breakpoint () at kit/memtrack.c:65
#1  0x0000555555557b82 in link_block (node=0x55555555d2a0, size=32) at kit/memtrack.c:115
#2  0x0000555555557d36 in mt_malloc (size=32) at kit/memtrack.c:157
#3  0x0000555555557d97 in mt_calloc (count=1, size=32) at kit/memtrack.c:167
#4  0x0000555555557454 in cmd_parse (sentence=0x55555555c100 <line> "$Z2,setpoint,1050.5,C*17\r\n", out=0x7fffffffb528) at src/cmd.c:150
#5  0x0000555555555bf6 in test_rejects_bad_sentences () at tests/test_link.c:94
#6  0x0000555555556e9d in main () at tests/test_link.c:243
(gdb) frame 4
(gdb) finish
Run till exit from #4  ... cmd_parse (...) at src/cmd.c:150
0x0000555555555bf6 in test_rejects_bad_sentences () at tests/test_link.c:94
94	    CHECK_EQ(CMD_ERR_CHECKSUM, cmd_parse(sentence_bad_sum("Z2,setpoint,1050.5,C", 0x01), &cmd));
Value returned is $2 = CMD_ERR_CHECKSUM
```

The sentence is `$Z2,setpoint,1050.5,C*17` — perfectly formed, but the correct checksum is
`16`. The call returns `CMD_ERR_CHECKSUM`, and block #49 is never freed. A sentence damaged
in a way that breaks its *structure* (a lost comma, a letter in the number) is rejected
earlier, on a path that cleans up; that is the missing 30 %.

### 1.5 The code

`src/cmd.c`, end of `cmd_parse()`:

```c
    status = take_field(&cursor, star, &cmd->unit);
    if (status != CMD_OK) {
        goto fail;
    }
    if (cursor <= star) {
        status = CMD_ERR_FIELD; /* a fifth field follows */
        goto fail;
    }

    /* Since protocol v1.3 the panel's checksum is verified, not just skipped. */
    if (cmd_checksum(body, (size_t)(star - body)) != (uint8_t)(hi * 16 + lo)) {
        return CMD_ERR_CHECKSUM;
    }

    *out = cmd;
    return CMD_OK;

fail:
    cmd_free(cmd);
    return status;
```

Every failure after the allocation goes through `fail:`, which frees the half-built command
— except the check that was added for v1.3. It `return`s directly. `cmd` is a local variable;
when the function returns, the only pointer to the object is gone, `*out` is still `NULL`,
and the caller has (correctly) been told it owns nothing.

## 2. Root cause

C has no destructors and no garbage collector: a block obtained from the heap lives until
somebody calls `free` on a pointer to it, and if the last pointer goes out of scope first,
the block can never be freed — it is leaked. "Somebody" is a convention of the program, not
of the language. Here the convention is in the header: on `CMD_OK` the caller owns the
command; on any other status the caller owns nothing, therefore `cmd_parse()` itself must
release whatever it had built. The function implements that convention with a single cleanup
label, and the v1.3 change added one exit that bypasses the label.

Per lost command: 32 + 3 + 9 + 2 = 46 bytes of payload in four blocks (plus allocator
overhead on the real target). At 5 lines/s and one damaged line in 200, of which about two
thirds only fail the checksum, that is roughly 60 lost commands per hour — the 48 KiB heap is
gone in the 18th hour, as in `make run`. An 8-hour bisque firing ends long before that and the
power cycle between firings resets the heap, which is why only long firings were affected.

## 3. The fix

```diff
--- src/cmd.c
+++ solution/src/cmd.c
@@ -185,7 +185,8 @@
 
     /* Since protocol v1.3 the panel's checksum is verified, not just skipped. */
     if (cmd_checksum(body, (size_t)(star - body)) != (uint8_t)(hi * 16 + lo)) {
-        return CMD_ERR_CHECKSUM;
+        status = CMD_ERR_CHECKSUM;
+        goto fail;
     }
 
     *out = cmd;
```

The checksum failure now leaves through the same cleanup as every other failure:
`cmd_free()` releases the three strings and the object (it copes with `NULL` members, so the
same label serves all stages of construction). Status codes and accepted sentences are
unchanged.

Verification:

```
$ make test
build/test_link
ok   test_decodes_a_valid_command
ok   test_rejects_bad_sentences
ok   test_queue_order_and_overrun
ok   test_heap_returns_to_baseline
ok   test_decoder_owns_nothing_afterwards
1459 check(s), 0 failure(s)
$ make run        (noisy part, last rows)
   24    432000      2086        0        2      152
   27    486000      2336        0        2      152
   30    540000      2636        0        2      152
firing completed
$ valgrind --leak-check=full build/firing_sim 1 50
==5273==     in use at exit: 0 bytes in 0 blocks
==5273==   total heap usage: 89,967 allocs, 89,967 frees, 5,266,269 bytes allocated
==5273== All heap blocks were freed -- no leaks are possible
```

### Alternative fixes

- **Verify the checksum before allocating anything.** The checksum depends only on the raw
  bytes between `$` and `*`, which are known right after the framing checks. Moving the test
  up there removes the path instead of repairing it and saves the allocations for every
  corrupted line. One thing to watch: a structurally broken sentence with a wrong checksum
  would then report `CMD_ERR_CHECKSUM` instead of `CMD_ERR_FIELD`/`CMD_ERR_VALUE`; the tests
  pin those statuses for a few sentences whose checksum is deliberately `00`, so this variant
  changes observable behaviour and needs the protocol owner's agreement.
- **`cmd_free(cmd); return CMD_ERR_CHECKSUM;`** in place. Correct, but it is the pattern that
  caused the bug: cleanup duplicated at each exit, waiting for the next exit to forget it.
- **No heap at all.** The fields are bounded (`CMD_FIELD_MAX`), so a command could be a
  fixed-size struct with inline `char[16]` members, passed by value or taken from a static
  pool. For a controller with a 48 KiB heap this is the better design: a leak becomes
  impossible and so does fragmentation. It changes `cmd.h`, which the rules of this exercise
  keep fixed.

## 4. Prevention

- **Coding rule — one exit after the first acquisition.** Once a function owns a resource,
  every failure leaves through a single cleanup label (`goto fail`), and a bare `return` below
  the first allocation is a review finding. (MISRA C:2012 Rule 15.5 "single point of exit" is
  the strict form of this; the Linux kernel coding style describes the `goto` cleanup idiom.)
- **Review question** for any change that adds a check to an existing function: *what does
  this function own at this line, and who owns it after my new `return`?*
- **Test** — the one this challenge ships: for every status code the decoder can return, feed
  a sentence that produces it and assert that the live-block count is back at its baseline.
  The existing functional test already had a checksum-error sentence; it checked the status
  and never looked at the heap. A counting allocator makes that check one line and works on
  every platform, including the target.
- **Exercise the error paths on the bench.** The bench line was quiet, so the rejection paths
  ran zero times in 72 hours. A soak test should inject the faults the field has (here: the
  simulator's damage rate) — and log heap usage, so that a slope is visible after an hour
  instead of a reset after eighteen.
- **Tools.** LeakSanitizer (`-fsanitize=address` on Linux) or Valgrind in CI on the unit tests
  would have failed the build the day v1.3 was merged. Static analysis did **not** find this
  one when tried here: `cppcheck 2.13 --enable=all`, `gcc 13.3 -fanalyzer` (also with
  `__attribute__((malloc, malloc(mt_free)))` on the wrappers) and clang-tidy 18
  `clang-analyzer-*` all reported nothing for `src/cmd.c`. Do not rely on them for leaks
  behind allocator wrappers.
- **On the target:** export the heap's free-bytes low-water mark as a diagnostic value. A
  number that only ever falls is visible to a service technician long before the first reset.
