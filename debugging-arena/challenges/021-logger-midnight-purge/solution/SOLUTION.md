# Solution - dbg-021-logger-midnight-purge

Everything quoted below was captured on Linux x86-64 with gcc 13.3, gdb 15.1 (addresses will
differ on your machine; line numbers refer to the unmodified `src/segstore.c`).

## Investigation

### 1. Turn the report into a source line

The debug heap says *what* happened (`access to FREED block #2 (48 bytes) at offset 40`) but
not *where*. The process dies from a real SIGSEGV, so a debugger stops on the faulting
instruction:

```console
$ gdb -q ./build/logdemo
(gdb) run > /dev/null
Program received signal SIGSEGV, Segmentation fault.
segstore_purge_before (st=st@entry=0x7ffff7fb9fe0, cutoff_ts=cutoff_ts@entry=1797827200) at src/segstore.c:173
173	    for (struct seg *s = st->head; s != NULL; s = s->next) {
(gdb) bt
#0  segstore_purge_before (st=st@entry=0x7ffff7fb9fe0, cutoff_ts=cutoff_ts@entry=1797827200) at src/segstore.c:173
#1  0x000055555555553d in main () at src/logdemo.c:52
(gdb) print s
$1 = (struct seg *) 0x7ffff7fb7fd0
(gdb) print removed
$3 = 1
```

So the fault is in the `for` line of the retention loop, after exactly one segment has been
removed (`removed = 1`). A `for` line holds three expressions; only one of them dereferences
`s`: the step `s = s->next`.

Which field is at offset 40?

```console
(gdb) ptype /o struct seg
/* offset      |    size */  type = struct seg {
/*      0      |       4 */    uint32_t id;
/*      4      |       4 */    uint32_t first_ts;
/*      8      |       4 */    uint32_t last_ts;
/*     12      |       4 */    uint32_t bytes;
/*     16      |       8 */    char *label;
/*     24      |       1 */    _Bool pinned;
/* XXX  7-byte hole      */
/*     32      |       8 */    struct seg *prev;
/*     40      |       8 */    struct seg *next;

                               /* total size (bytes):   48 */
                             }
```

Offset 40 is `next`, and 48 bytes is `sizeof(struct seg)`: the program read `s->next` out of a
`struct seg` that had already been freed.

A trap worth knowing: `print *s` in gdb still *works* at this point and shows the old
contents (`{id = 100, ..., next = 0x7ffff7fb3fd0}`). The debugger reads the inferior's memory
through `ptrace`, which ignores page protections; the program itself cannot read that page.
"gdb can print it" does not mean "the pointer is valid".

### 2. Who freed block #2?

Block numbers are stable from run to run, and the kit can stop when a given block is
allocated or freed:

```console
(gdb) break main
(gdb) run > /dev/null
(gdb) set var mem_watch_serial = 2
(gdb) break mem_watch_hit
(gdb) continue
Breakpoint 2, mem_watch_hit (serial=2, ptr=0x7ffff7fb7fd0) at kit/mem.c:20
#1  0x0000555555555d2c in mem_alloc (size=<optimized out>, size@entry=48) at kit/mem.c:190
#2  0x0000555555555eef in mem_calloc (count=count@entry=1, size=size@entry=48) at kit/mem.c:241
#3  0x0000555555555682 in segstore_add (st=st@entry=0x7ffff7fb9fe0, info=info@entry=0x7fffffffb560) at src/segstore.c:99
(gdb) continue
Breakpoint 2, mem_watch_hit (serial=2, ptr=0x7ffff7fb7fd0) at kit/mem.c:20
(gdb) bt 5
#0  mem_watch_hit (serial=2, ptr=0x7ffff7fb7fd0) at kit/mem.c:20
#1  0x0000555555555e6f in mem_free (ptr=ptr@entry=0x7ffff7fb7fd0) at kit/mem.c:223
#2  0x00005555555555ed in release_seg (s=s@entry=0x7ffff7fb7fd0) at src/segstore.c:68
#3  0x000055555555586d in segstore_purge_before (st=st@entry=0x7ffff7fb9fe0, cutoff_ts=cutoff_ts@entry=1797827200) at src/segstore.c:178
#4  0x000055555555553d in main () at src/logdemo.c:52
```

Allocated by `segstore_add` (it is the first segment, id 100), freed at line 178 by
`segstore_purge_before`, read at line 173 by `segstore_purge_before`.

### 3. The same three facts from AddressSanitizer in one step

```console
$ make SAN=1 run
==6479==ERROR: AddressSanitizer: heap-use-after-free on address 0x504000000038 at pc 0x561a93a6a25a bp 0x7ffcfb3fa550 sp 0x7ffcfb3fa540
    #0 0x561a93a6a259 in segstore_purge_before src/segstore.c:173
    #1 0x561a93a68dcf in main src/logdemo.c:52
...
freed by thread T0 here:
    #0 0x7ff1374fc4d8 in free ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:52
    #1 0x561a93a6a485 in mem_free kit/mem.c:45
    #2 0x561a93a6937a in release_seg src/segstore.c:68
    #3 0x561a93a6a187 in segstore_purge_before src/segstore.c:178
...
previously allocated by thread T0 here:
    #0 0x7ff1374fd9c7 in malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0x561a93a6a454 in mem_alloc kit/mem.c:31
    #2 0x561a93a6a4af in mem_calloc kit/mem.c:241
```

Use, free, allocation: every lifetime bug is solved by getting these three stacks. ASan gives
them for free; with gdb you collect them yourself.

## Root cause

```c
for (struct seg *s = st->head; s != NULL; s = s->next) {    /* line 173 */
    if (s->pinned || s->last_ts >= cutoff_ts) {
        continue;
    }
    unlink_seg(st, s);
    release_seg(s);                                         /* line 178: *s stops existing */
    removed++;
}                                                           /* then: s = s->next */
```

The step expression of a `for` loop runs *after* the body. When the body has released the
record, `s = s->next` reads a member of an object whose lifetime has ended. C11 6.2.4p2:
"If an object is referred to outside of its lifetime, the behavior is undefined. The value of
a pointer becomes indeterminate when the object it points to reaches the end of its
lifetime." `free()` does not have to change a single byte for this to be wrong.

**Why it worked for a year.** Undefined behaviour includes "appears to work". I built the
replay against the plain C library heap without any checker
(`gcc -DMEM_PASSTHROUGH ... -o demo_libc`) and it printed the correct result:
`retention: removed 5 segments older than 48 h`, seven segments left, `heap blocks still
allocated: 0`. glibc's `free()` only overwrites the first 16 bytes of a small freed block
(its free-list link and a double-free key); `next` sits at offset 40 and survives, and
nothing else allocates between the `free()` and the read. The simulator therefore reads a
stale but still correct pointer every time.

**Why it broke on the new board.** The bug did not arrive with the new SDK; the luck ended.
Any allocator that does more to a freed block (poisons it, merges it with a neighbour and
writes a larger header, or hands it to an interrupt-driven allocation in between) turns the
stale read into garbage, and the loop then walks into the weeds. The "third night" detail in
the report fits: with a 48-hour retention the first two nightly passes remove nothing, so the
defective path is not executed at all until night three.

**Why the quota path was fine.** `segstore_enforce_quota()` and `segstore_destroy()` save
`s->next` in a local before releasing `s`. The defect is one loop that was written
differently from its two siblings.

## The fix

`solution/src/segstore.c`:

```c
struct seg *s = st->head;
while (s != NULL) {
    struct seg *next = s->next;     /* read the link while the record still exists */
    if (!s->pinned && s->last_ts < cutoff_ts) {
        unlink_seg(st, s);
        release_seg(s);
        removed++;
    }
    s = next;
}
```

It is correct because after `release_seg(s)` nothing reads through `s` any more: the only
value needed from the record, its successor, was copied out while the record was alive, and
`unlink_seg()` does not touch the successor's own `next`.

Result: `make test` prints `all tests passed`, `make run` prints the expected seven segments
and `heap blocks still allocated: 0`, and `make SAN=1 test` is clean.

## Alternative fixes

* Keep the `for` statement but make the body responsible for advancing:
  `for (s = st->head; s != NULL; s = next) { next = s->next; ... }`.
* Pointer-to-pointer iteration (`struct seg **pp = &st->head; while (*pp) ...`), which removes
  the special case for the head; overkill for a doubly linked list but the standard idiom for
  singly linked ones.
* Two passes: first move every expired record to a private "doomed" list, then free that list.
  More code, but nothing is ever freed while the main list is being walked - the pattern to
  prefer when callbacks or locks are involved.

Not fixes: removing the `release_seg()` call (leak; the tests count blocks), or setting
`s->next` to something clever before freeing (still a read from a dead object).

## Prevention

* **Coding rule:** a loop that may remove the current element never uses the element in its
  step expression. Provide one "safe" iteration helper per container (the Linux kernel's
  `list_for_each_entry_safe` exists for exactly this) and forbid hand-written variants.
* **Review question:** "after this `free`, which expressions still mention the pointer?"
  Read the `for (...)` header too, not only the braces.
* **Tests:** run the unit tests on a heap that makes stale access fatal. `make SAN=1 test`
  (AddressSanitizer) would have reported this bug the first time the retention test ran;
  the page-per-block heap in `kit/` gives the same guarantee where ASan is not available.
  For firmware, enable the SDK's heap poisoning option in debug builds if it has one.
* **Static analysis:** checked on this file with gcc 13.3 and clang 18.1. Analysing
  `src/segstore.c` on its own finds nothing (`gcc -fanalyzer -c src/segstore.c` and
  `clang --analyze src/segstore.c` are both silent): the analysers do not know that
  `mem_free()` releases memory. Letting gcc see through the wrapper does work:

  ```console
  $ gcc -std=c11 -O1 -fanalyzer -flto -Iinclude -Ikit -DMEM_PASSTHROUGH src/segstore.c kit/mem.c src/logdemo.c
  src/segstore.c:173:49: warning: use after 'free' of 's_5' [CWE-416] [-Wanalyzer-use-after-free]
  ```

  (the same run also prints one unrelated false positive in `logdemo.c`). Lesson: a custom
  allocator blinds the tools unless you run them in a configuration where the wrapper is
  transparent.
* **Test data:** the simulator only ever ran the first two nights. A retention test that
  does not let any segment age out tests nothing.
