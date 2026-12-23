# Solution - dbg-022-fwinfo-damaged-image

Captured on Linux x86-64 with gcc 13.3 and gdb 15.1. Line numbers refer to the unmodified
`src/fwimage.c`.

## Investigation

### 1. Where does it abort?

```console
$ gdb -q --args ./build/fwinfo build/samples/bitflip.img
(gdb) run
mem: DOUBLE FREE of block #5 (9200 bytes), address 0x7ffff7fb1c10
Program received signal SIGABRT, Aborted.
(gdb) bt
#3  0x00007ffff7c4527e in __GI_raise (sig=sig@entry=6) at ../sysdeps/posix/raise.c:26
#4  0x00007ffff7c288ff in __GI_abort () at ./stdlib/abort.c:79
#5  0x00005555555560d0 in mem_free (ptr=0x7ffff7fb1c10) at kit/mem.c:220
#6  0x0000555555555774 in fw_image_free (img=img@entry=0x7ffff7fb9fe0) at src/fwimage.c:176
#7  0x0000555555555aac in fw_image_parse (buf=buf@entry=0x7ffff77ff000 "FWPK\001", len=len@entry=10328, out=out@entry=0x7fffffffb568, bad_segment=bad_segment@entry=0x7fffffffb570) at src/fwimage.c:166
#8  0x00005555555555e8 in main (argc=2, argv=0x7fffffffb6d8) at src/fwinfo.c:53
```

The second release is the cleanup loop of `fw_image_free()` (line 176), called from the
`fail:` label of `fw_image_parse()` (line 166). 9200 bytes is the size of `.text`, the
segment with the inverted bit. That is only the *second* free; it looks innocent.

### 2. Follow block #5 through its life

```console
(gdb) break main
(gdb) run
(gdb) set var mem_watch_serial = 5
(gdb) break mem_watch_hit
(gdb) continue
Breakpoint 2, mem_watch_hit (serial=5, ptr=0x7ffff7fb1c10) at kit/mem.c:20
(gdb) bt
#1  0x0000555555555f96 in mem_alloc (size=<optimized out>) at kit/mem.c:190
#2  0x00005555555559b2 in load_segment (total_len=10328, buf=0x7ffff77ff000 "FWPK\001", entry=0x7ffff77ff030 ".text", seg=0x7ffff7fb7fc0) at src/fwimage.c:87
#3  fw_image_parse (...) at src/fwimage.c:144
#4  0x00005555555555e8 in main (argc=2, argv=0x7fffffffb6d8) at src/fwinfo.c:53
(gdb) continue
Breakpoint 2, mem_watch_hit (serial=5, ptr=0x7ffff7fb1c10) at kit/mem.c:20
(gdb) bt
#1  0x00005555555560d9 in mem_free (ptr=0x7ffff7fb1c10) at kit/mem.c:223
#2  0x0000555555555a00 in load_segment (total_len=10328, buf=0x7ffff77ff000 "FWPK\001", entry=0x7ffff77ff030 ".text", seg=0x7ffff7fb7fc0) at src/fwimage.c:94
#3  fw_image_parse (...) at src/fwimage.c:144
(gdb) continue
mem: DOUBLE FREE of block #5 (9200 bytes), address 0x7ffff7fb1c10
Program received signal SIGABRT, Aborted.
```

Allocated at line 87 (`seg->data = mem_alloc(seg->length)`), freed at line 94 (the CRC
mismatch branch of `load_segment()`), freed again at line 176.

### 3. AddressSanitizer says the same in one report

```console
$ make SAN=1 run
==24797==ERROR: AddressSanitizer: attempting double-free on 0x525000000100 in thread T0:
    #1 0x55bfbf87d750 in mem_free kit/mem.c:45
    #2 0x55bfbf87c266 in fw_image_free src/fwimage.c:176
    #3 0x55bfbf87d1b7 in fw_image_parse src/fwimage.c:166
    #4 0x55bfbf87b90a in main src/fwinfo.c:53
freed by thread T0 here:
    #1 0x55bfbf87d750 in mem_free kit/mem.c:45
    #2 0x55bfbf87cdcf in load_segment src/fwimage.c:94
    #3 0x55bfbf87cdcf in fw_image_parse src/fwimage.c:144
previously allocated by thread T0 here:
    #1 0x55bfbf87d71f in mem_alloc kit/mem.c:31
    #2 0x55bfbf87cb34 in load_segment src/fwimage.c:87
```

### 4. What the station saw

Built against the plain C library heap (`-DMEM_PASSTHROUGH`, no sanitizer), the tool printed
`double free or corruption (top)` and exited with status 134 on my machine: glibc happens to
notice this particular double free. It is not obliged to; a smaller segment, another C
library or another allocation pattern can turn the same defect into silent heap corruption.

## Root cause

```c
seg->data = mem_alloc(seg->length);                    /* line 87: the image now owns it */
...
if (crc32_update(0, seg->data, seg->length) != seg->crc) {
    mem_free(seg->data);                               /* line 94: local cleanup ...      */
    return FW_ERR_SEGMENT_CRC;                         /* ... but seg->data still points there */
}
```

```c
fail:
    fw_image_free(img);                                /* line 166 */
...
for (size_t i = 0; i < img->segment_count; i++) {
    mem_free(img->segments[i].data);                   /* line 176: frees it again */
}
```

`seg` is not a local object: it is `&img->segments[i]`, a slot inside the image. Once the
address of the payload copy has been stored there, the image owns the block and
`fw_image_free()` will release it. The CRC branch then does a second, "tidy" release of its
own and leaves the stale address in `seg->data`. C has no notion of a pointer becoming
invalid by itself: `mem_free(p)` does not change `p`, and passing the same address to
`free()` twice is undefined behaviour (C11 7.22.3.3p2: "if the space has been deallocated by
a call to free or realloc, the behavior is undefined").

Two cleanup strategies were mixed: *each function undoes its own work* and *one common
cleanup undoes everything*. Each is fine alone. Together they need a hand-over protocol, and
there was none.

**Why truncated files were always fine.** A truncated file is rejected in `check_header()`
(`rd32(buf + 16) > len`), before anything is allocated. The other error returns of
`load_segment()` (layout checks, out of memory) happen before `seg->data` holds a block. The
CRC branch is the only error path that runs with the block attached, and it needs a file
that has the right length but wrong content - rarer than a short download.

## The fix

`solution/src/fwimage.c` removes the local release:

```c
if (crc32_update(0, seg->data, seg->length) != seg->crc) {
    /* The payload copy stays attached to the segment: the image owns it from the moment
     * seg->data is set, and fw_image_free() is the one place that releases it. */
    return FW_ERR_SEGMENT_CRC;
}
```

Correct because every block now has exactly one owner and one release site: the image
structure owns everything reachable from it, `mem_calloc()` zero-fills the segment array so
slots that were never loaded hold NULL (which `mem_free()` ignores), and both the success
path (`fw_image_free()` by the caller) and every failure path (`goto fail`) go through the
same function.

After the fix: `make run` prints
`fwinfo: build/samples/bitflip.img: segment 1: payload CRC mismatch` with exit status 3,
`make test` prints `all tests passed`, and `make SAN=1 test` is clean.

## Alternative fixes

* Keep the local release and clear the slot: `mem_free(seg->data); seg->data = NULL;`.
  Equally correct (the cleanup then frees NULL). It keeps two release sites alive, so the
  next edit can break it again.
* Verify the CRC on the file buffer *before* allocating
  (`crc32_update(0, buf + offset, seg->length)`), so the failure path owns nothing. This is
  also the cheaper order of operations.
* Have `load_segment()` work on a local pointer and store it into `seg->data` only on
  success ("commit at the end"); then local cleanup is right and the common cleanup never
  sees a half-built segment.

Not fixes: deleting the loop in `fw_image_free()` (leaks every valid image; the tests count
blocks) or skipping "the failed index" in the cleanup (the next person adds an error path
after the allocation and the leak or the double free is back).

## Prevention

* **Coding rule:** one owner, one release site. In `goto fail` style, helper functions
  either never free what they attached to the shared object, or they free it *and* reset the
  field in the same statement. A project macro such as
  `#define MEM_FREE(p) do { mem_free(p); (p) = NULL; } while (0)` makes the second form the
  default.
* **Review question:** for every `free` in an error branch: "is the address also stored
  somewhere that the caller's cleanup will visit?"
* **Tests:** error paths need the same coverage as the happy path. The two tests that find
  this bug in milliseconds are in `tests/test_fwimage.c`: truncate at every length, and
  invert one bit at every byte position. Neither needs a corpus of real bad files. Run them
  on a heap that makes a double free fatal (the kit heap or `make SAN=1`).
* **Tools:** AddressSanitizer reports a double free with all three stacks. Static analysis
  did *not* find this one (checked with gcc 13.3 and clang 18.1): `gcc -fanalyzer -c
  src/fwimage.c` is silent, and so is the whole-program run that found the defect of
  challenge 021 (`gcc -O1 -fanalyzer -flto -DMEM_PASSTHROUGH` over all sources).
  `clang --analyze src/fwimage.c` prints one warning, "Dereference of null pointer" at
  line 176, which is a false positive: it does not know that `mem_calloc()` zero-fills the
  image, so it believes `segment_count` can be non-zero while `segments` is NULL. Two free
  sites separated by a function call and a `goto` are hard for today's analysers; dynamic
  checking on the error paths is what catches them.
* **Fuzzing:** a parser of files that arrive over a network is a textbook fuzz target
  (libFuzzer/AFL++ with ASan); the bit-flip loop in the tests is the poor man's version.
