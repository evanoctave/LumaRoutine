# Solution - The CAN log decoder that dies on Tuesday's capture

Tool output below was captured on Linux x86-64 with gcc 13.3, gdb 15.1 and the Makefile's
default flags (`-O0 -g`). Addresses will differ on your machine; line numbers will not.

## 1. Reproduce

```console
$ make run
build/candecode data/rigB-2026-12-01.log
...
1764583200.471  BATTERY         voltage=48.08 V  current=-2.8 A  soc=87.0 %
make: *** [Makefile:41: run] Segmentation fault
```

Deterministic, same place every time. A crash that reproduces on demand is the easy kind: put
it under a debugger before reading a single line of source.

## 2. Investigation with gdb

```console
$ gdb -q --args build/candecode data/rigB-2026-12-01.log
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
0x00005555555557f8 in decode_frame (frame=0x7fffffffb3f0, out=0x7ffff7e045c0 <_IO_2_1_stdout_>, stats=0x7fffffffb550) at src/decode.c:45
45	    if (frame->dlc < msg->min_dlc) {
(gdb) bt
#0  0x00005555555557f8 in decode_frame (frame=0x7fffffffb3f0, out=0x7ffff7e045c0 <_IO_2_1_stdout_>, stats=0x7fffffffb550) at src/decode.c:45
#1  0x00005555555559ca in decode_stream (in=0x5555555592a0, out=0x7ffff7e045c0 <_IO_2_1_stdout_>, stats=0x7fffffffb550) at src/decode.c:82
#2  0x0000555555555bec in main (argc=2, argv=0x7fffffffb6a8) at src/main.c:31
```

Line 45 dereferences two pointers, `frame` and `msg`. `frame` is visibly a stack address.
The other one:

```console
(gdb) print msg
$1 = (const msg_def_t *) 0x0
(gdb) print/x frame->id
$2 = 0x310
```

`msg` is NULL, and the frame being decoded has identifier `0x310`. One frame up, the raw log
line confirms it:

```console
(gdb) up
#1  0x00005555555559ca in decode_stream (...) at src/decode.c:82
82	        (void)decode_frame(&frame, out, stats);
(gdb) x/s line
0x7fffffffb410:	"(1764583200.473112) can0 310#03F900F904\n"
```

`grep -n '310#' data/rigB-2026-12-01.log` shows this is line 17 of the log, the first of three
frames with that identifier. `grep -c '310#' data/rigA-2026-11-24.log` prints 0: rig A has no
node that sends `0x310`. That is the whole difference between the two captures.

The kernel also tells you which address was touched, and it is not 0:

```console
(gdb) print $_siginfo._sifields._sigfault.si_addr
$3 = (void *) 0x10
(gdb) ptype/o msg_def_t
type = struct {
/*      0      |       4 */    uint32_t id;
/* XXX  4-byte hole      */
/*      8      |       8 */    const char *name;
/*     16      |       1 */    uint8_t min_dlc;
/* XXX  7-byte hole      */
/*     24      |       8 */    const signal_def_t *signals;
/*     32      |       8 */    size_t signal_count;

                               /* total size (bytes):   40 */
                             }
```

`msg->min_dlc` is "the byte at address `msg` + 16". With `msg == 0` that is address `0x10`.
A small fault address that equals a member offset is the signature of a field access through
a NULL struct pointer; you will see it again in crash logs that have no debugger attached.

### The same thing with AddressSanitizer

```console
$ make SAN=1 run
build-san/candecode data/rigB-2026-12-01.log
src/decode.c:45:25: runtime error: member access within null pointer of type 'const struct msg_def_t'
AddressSanitizer:DEADLYSIGNAL
=================================================================
==6364==ERROR: AddressSanitizer: SEGV on unknown address 0x000000000010 (pc 0x559a0ca96dd9 bp 0x7fff5dcbee10 sp 0x7fff5dcbedd0 T0)
==6364==The signal is caused by a READ memory access.
==6364==Hint: address points to the zero page.
    #0 0x559a0ca96dd9 in decode_frame src/decode.c:45
    #1 0x559a0ca975af in decode_stream src/decode.c:82
    #2 0x559a0ca97e51 in main src/main.c:31
```

The first line is UBSan (file, line and column of the null member access); the block is ASan's
report of the signal: a READ of address `0x10`, "points to the zero page", with the same three
frames.

## 3. Root cause

`msgdb_find()` returns NULL for an identifier that is not in the table - its header says so.
`decode_frame()` uses the result without looking at it:

```c
const msg_def_t *msg = msgdb_find(frame->id);
...
if (frame->dlc < msg->min_dlc) {      /* msg == NULL for id 0x310 */
```

The language rule: dereferencing a null pointer is undefined behaviour (C11 6.5.3.2 paragraph
4 and its footnote). The C standard does not promise a crash. The crash comes from the
operating system: Linux and macOS never map the first page of a process's address space, so
the load from address `0x10` raises a page fault that the kernel cannot resolve, and it
delivers SIGSEGV. On a microcontroller without an MPU the same read simply returns whatever is
at address `0x10` (on an STM32 booted from flash that is inside the vector table) and the program carries on
with garbage - which is why this habit has to be fixed on the host, where it is loud.

The design error behind the missing `if`: the author tested with captures from one rig, where
every identifier on the bus was in the database, and silently assumed "lookup always
succeeds". `decode.h` even documents the right behaviour (count in `unknown_ids`, print
nothing, return `DECODE_UNKNOWN_ID`) and `decode_print_stats()` prints the counter; the code
that should feed it was never written. Rig B has one extra node.

## 4. The fix

`solution/src/decode.c`:

```diff
     stats->frames++;
 
+    /* Traffic the database does not describe is normal on a shared bus: count it, print
+     * nothing (see decode.h). */
+    if (msg == NULL) {
+        stats->unknown_ids++;
+        return DECODE_UNKNOWN_ID;
+    }
+
     if (frame->dlc < msg->min_dlc) {
```

Why this is correct: it is the behaviour the header already promises, it handles every
identifier outside the table (not only `0x310`), and it leaves the output for known frames
untouched.

```console
$ make run          # with the fix
...
1764583201.111  MOTOR_STATUS    speed=1460 rpm  current=6.64 A  temp=33 degC  fault=0
frames:          36
decoded:         33
unknown ids:     3
short frames:    0
malformed lines: 0
$ make test
...
7 case(s) run, 0 failed
ALL TESTS PASSED
```

## 5. Alternatives

- **Add `0x310` to the database.** That makes Tuesday's log decode and leaves the crash in
  place for the next unknown identifier. The tests send several other identifiers for exactly
  this reason. Adding the message may still be worth doing - as a separate change, from the
  bus specification, not from guessing at five bytes.
- **Return a sentinel "UNKNOWN" definition from `msgdb_find()` instead of NULL.** A legitimate
  pattern (the "null object"): callers can no longer crash. Here it would have to carry
  `signal_count == 0` and the decoder would still need a branch to count the frame and to
  print nothing, so it saves nothing and changes a documented interface.
- **Filter in `decode_stream()` before calling `decode_frame()`.** Fixes the tool, leaves the
  public function `decode_frame()` crashing for its other callers (the tests call it
  directly). Check a pointer where it is dereferenced, or make the precondition explicit in
  the header - not somewhere upstream that happens to be on today's call path.

## 6. Prevention

- **Coding rule.** A function that can return NULL says so in its header (this one does), and
  every call site either checks the result on the next line or carries a comment explaining
  why NULL is impossible. "It never failed in testing" is not such a comment.
- **Review question.** For every lookup, `find`, `get`, `strchr`, `strtok`, `fopen`, `getenv`,
  `malloc` in a diff: "what happens on the line after this when it returns NULL?"
- **Test.** A decoder test fed only identifiers from its own database tests half the function.
  Every table lookup needs a "not in the table" case. One three-line test would have caught
  this in October.
- **Static analysis.** Actually run on this code:
  - `gcc -std=c11 -Iinclude -fanalyzer -c src/decode.c` - silent. Looking at one file, the
    analyzer cannot see that `msgdb_find()` may return NULL.
  - `gcc -std=c11 -Iinclude -O2 -flto -fanalyzer src/*.c -o build/candecode-lto` - reports it:
    `src/decode.c:45:25: warning: dereference of NULL 'msg_23' [CWE-476] [-Wanalyzer-null-dereference]`.
    Whole-program analysis is what makes the difference.
  - `cppcheck --enable=warning -Iinclude src` and `clang-tidy -checks='clang-analyzer-*'` on
    `src/decode.c` alone - both silent about this line (tried with cppcheck and clang-tidy as
    installed on the authoring machine).
  - With gcc and clang you can also mark the lookup `__attribute__((warn_unused_result))`;
    that catches ignoring the result, not failing to check it. There is no substitute for
    the test.
- **In CI.** Run the test suite once under `-fsanitize=address,undefined`. It does not find
  more than the plain run here, but the report names file, line and "null pointer" in one
  line of log, with no debugger session needed.
