# Solution — The image scanner that gives up on large archives

**Root cause in one sentence:** `file_size()` in `src/image.c` opens the image to measure it
and closes the stream on every error path but not on the successful one, so each image that
can be measured costs one `FILE` and one descriptor for the rest of the process's life.

Everything below was run on Linux x86-64 (gcc 13.3, gdb 15.1, strace, Valgrind 3.22); the
outputs are pasted from those runs. Nothing was run on macOS.

## 1. Investigation

### 1.1 Read the error for what it is

`UNREADABLE: Too many open files` is `strerror(EMFILE)`: `open()` failed because this process
already holds as many descriptors as its soft limit allows. The limit in `make run` is 64;
three are stdin/stdout/stderr; the first failure is image 61. One descriptor per image, kept.
On the server: limit 1024, first failure near image 1021, and one more unreadable image for
every release added — exactly the ticket.

### 1.2 Watch the descriptors

```
$ strace -e trace=openat,close build/fwscan -q build/archive 2>&1 | grep -v '\.so'
openat(AT_FDCWD, "build/archive", O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_DIRECTORY) = 3
close(3)                                = 0
openat(AT_FDCWD, "build/archive/rel-0001.fwi", O_RDONLY) = 3
openat(AT_FDCWD, "build/archive/rel-0001.fwi", O_RDONLY) = 4
close(4)                                = 0
openat(AT_FDCWD, "build/archive/rel-0002.fwi", O_RDONLY) = 4
openat(AT_FDCWD, "build/archive/rel-0002.fwi", O_RDONLY) = 5
close(5)                                = 0
openat(AT_FDCWD, "build/archive/rel-0003.fwi", O_RDONLY) = 5
openat(AT_FDCWD, "build/archive/rel-0003.fwi", O_RDONLY) = 6
close(6)                                = 0
...
```

The directory is opened and closed properly (descriptor 3 is reused). Then every image is
opened **twice** and only the second descriptor is closed. `open()` always returns the lowest
free number, so the numbers creep up by one per image: 3/4, 4/5, 5/6 … The totals:

```
$ strace -c -e trace=openat,close build/fwscan -q build/archive 2>&1 | tail -5
% time     seconds  usecs/call     calls    errors syscall
------ ----------- ----------- --------- --------- ----------------
 73.85    0.000384           0       603           openat
 26.15    0.000136           0       303           close
```

603 opens (the loader cache, libc and the directory, then 600 for 300 images), 303 closes:
300 missing.
With the limit at 64 the trace shows the moment it breaks:

```
openat(AT_FDCWD, "build/archive/rel-0061.fwi", O_RDONLY) = -1 EMFILE (Too many open files)
```

### 1.3 Who makes the open that is never closed?

`fio` knows what is open. Stop just before the summary is printed and ask:

```
$ gdb -q -batch -ex 'break main.c:57' -ex run -ex 'call fio_dump_open(stdout)' \
      --args build/fwscan -q build/archive
...
fio: 300 file(s) open
  #1      rb  build/archive/rel-0001.fwi
  #3      rb  build/archive/rel-0002.fwi
  #5      rb  build/archive/rel-0003.fwi
  #7      rb  build/archive/rel-0004.fwi
  ...
```

Odd serial numbers only: of the two opens per image, the first one survives. The first open
in the whole run is therefore one of them:

```
$ gdb -q -batch -ex 'break fio_open' -ex run -ex bt --args build/fwscan -q build/archive
Breakpoint 1, fio_open (path=0x55555555a2d0 "build/archive/rel-0001.fwi", mode=0x55555555708f "rb") at kit/fio.c:24
#0  fio_open (path=0x55555555a2d0 "build/archive/rel-0001.fwi", mode=0x55555555708f "rb") at kit/fio.c:24
#1  0x000055555555583e in file_size (path=0x55555555a2d0 "build/archive/rel-0001.fwi", size=0x7fffffffb4ec) at src/image.c:34
#2  0x0000555555555c2e in image_check (path=0x55555555a2d0 "build/archive/rel-0001.fwi", info=0x7fffffffb4e0) at src/image.c:112
#3  0x000055555555614d in scan_directory (dir=0x7fffffffbf34 "build/archive", report=0x5555555554e9 <print_image>, ctx=0x7fffffffb544, summary=0x7fffffffb550) at src/scan.c:117
#4  0x00005555555556cb in main (argc=3, argv=0x7fffffffb6c8) at src/main.c:51
```

Valgrind can produce the same answer without any wrapper, if asked about descriptors rather
than memory:

```
$ valgrind --track-fds=yes build/fwscan -q build/archive
==30520== FILE DESCRIPTORS: 303 open (3 std) at exit.
==30520== Open file descriptor 302: build/archive/rel-0300.fwi
==30520==    at 0x4982085: open (open64.c:41)
==30520==    ...
==30520==    by 0x48ECCD1: fopen@@GLIBC_2.2.5 (iofopen.c:86)
==30520==    by 0x10A362: fio_open (fio.c:29)
==30520==    by 0x10983D: file_size (image.c:34)
==30520==    by 0x109C2D: image_check (image.c:112)
==30520==    by 0x10A14C: scan_directory (scan.c:117)
==30520==    by 0x1096CA: main (main.c:51)
```

### 1.4 The code

```c
static int file_size(const char *path, uint32_t *size)
{
    FILE *file = fio_open(path, "rb");
    if (file == NULL) {
        return -1;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        int saved = errno;
        fio_close(file);
        errno = saved;
        return -1;
    }
    long end = ftell(file);
    if (end < 0) {
        int saved = errno;
        fio_close(file);
        errno = saved;
        return -1;
    }
    if ((unsigned long)end > UINT32_MAX) {
        fio_close(file);
        errno = EFBIG;
        return -1;
    }
    *size = (uint32_t)end;
    return 0;
}
```

Three error exits, each with a careful close that even preserves `errno`. The exit that is
taken every single time, `return 0`, has none. The test results fit: the only single-image
check that leaves nothing open is the one on a file that does not exist (the first `return
-1`, before anything was acquired) — "6 of 7".

`image_check()` itself is fine: it opens the image once more, hands the stream to
`check_stream()` and closes it at one place whatever the verdict.

## 2. Root cause

A `FILE *` from `fopen()` owns two things: a heap-allocated stream object with its buffer,
and a file descriptor — an index into the kernel's per-process table of open files. Neither
is released when the pointer goes out of scope; only `fclose()` does that. The table has a
soft size limit (`RLIMIT_NOFILE`, `ulimit -n`): 1024 by default on most Linux systems, 256 on
macOS. When it is full, every `open`, `socket`, `pipe`, `opendir`, `accept`… in the process
fails with `EMFILE`, wherever it is called from. That is why the damage shows up far from its
cause: in the report line of an innocent file, or in `opendir()` of the next scan.

The function was written error-path-first. The author paired each failure with its cleanup
and then finished the function with the obvious last line. "Opened here, closed on the three
branches I was thinking about" is not the same as "closed on every path".

**Why valgrind said "definitely lost: 0 bytes" (task 3).** It was right. Memcheck's leak
check answers one question: *is there heap memory to which no pointer exists any more?* A
stream that was never closed is still referenced from the C library's list of open streams
(that list is how `exit()` can flush them all), so its memory is "still reachable", not lost
— 600 blocks of it in a 300-image run:

```
==32164== LEAK SUMMARY:
==32164==    definitely lost: 0 bytes in 0 blocks
==32164==    still reachable: 159,300 bytes in 600 blocks
```

And a descriptor is not memory at all: it is a kernel resource, invisible to a heap checker
unless you ask for it (`--track-fds=yes`). The 50-image run also stayed far below any limit.
The tool answered the question it was asked; it was the wrong question.

## 3. The fix

```diff
--- src/image.c
+++ solution/src/image.c
@@ -54,6 +54,7 @@
         return -1;
     }
     *size = (uint32_t)end;
+    fio_close(file);
     return 0;
 }
```

Now every path out of `file_size()` after a successful open closes the stream: the function
acquires and releases within itself and its caller never learns that a file was involved.

Verification (limit still 64):

```
$ make test
build/test_scan
ok   test_single_image_verdicts
ok   test_scan_reports_every_image_in_name_order
ok   test_scan_gives_back_what_it_took
ok   test_one_check_gives_back_what_it_took
ok   test_archive_larger_than_descriptor_limit
63 check(s), 0 failure(s)
$ make run
...
exit status: 1
rel-0041.fwi           BAD PAYLOAD CRC
rel-0077.fwi           BAD LENGTH
rel-0138.fwi           BAD PAYLOAD CRC
rel-0208.fwi           BAD LENGTH
rel-0235.fwi           BAD PAYLOAD CRC
300 image(s): 295 ok, 2 BAD LENGTH, 3 BAD PAYLOAD CRC
```

(Exit status 1 is correct: five images really are damaged.)

### Alternative fixes

- **Restructure `file_size()` with one exit:** compute a result, `fio_close(file)` once at
  the bottom, return. This is the more robust shape — the next person who adds a check cannot
  forget the close because there is nowhere to forget it.
- **Open once.** `image_check()` opens the file anyway; measure it on that stream
  (`fseek(f, 0, SEEK_END)`, `ftell`, `rewind`) and delete the second open. Halves the system
  calls and removes a small race (the file could be replaced between the two opens).
- **Do not open at all for the size:** `stat()`/`fstat()` (POSIX) return `st_size` without
  creating a stream. `fstat(fileno(f), &st)` on the already-open stream is the usual idiom.

Not a fix: raising `ulimit -n`. It moves the cliff from release 1021 to release 4093.

## 4. Prevention

- **Coding rule:** a function that acquires a resource and does not hand it to its caller
  releases it at exactly one place (single exit or `goto out`). If you find yourself writing
  the second `close` in a function, restructure.
- **Review question:** for every `fopen`/`open`/`socket`/`opendir`/`malloc` in a diff — *show
  me the release on the success path*. Error paths get attention because they look
  dangerous; the path that runs a thousand times a night is the one that hurts.
- **Test** (the ones shipped here): count open handles before and after the operation, and
  run the suite once with `RLIMIT_NOFILE` set low (`setrlimit` in the test, or `ulimit -n 64`
  in CI). A leak of one descriptor per item then fails after sixty items instead of after
  three years of releases. The independent check — "the lowest free descriptor number is
  unchanged" — needs no wrapper and works on any POSIX system.
- **Tools:** `valgrind --track-fds=yes` in the nightly CI run of the tool itself;
  `strace -c` as a two-second sanity check that opens ≈ closes; on a live process
  `ls /proc/<pid>/fd | wc -l` (Linux) or `lsof -p <pid>` (macOS/Linux). Compiler warnings do
  not help here: gcc 13 and clang 18 build the broken file without a diagnostic under
  `-Wall -Wextra -Wpedantic`.
- **Operations:** when a tool hits `EMFILE`, raising the limit is a workaround that needs a
  ticket for the cause attached. A process whose descriptor count grows with its input size
  is leaking unless its design says otherwise.
