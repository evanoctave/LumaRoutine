---
id: dbg-007-fwscan-large-archive-readme
title: "The image scanner that gives up on large archives"
type: challenge
domain: debugging
tags: [resource-leak, file-descriptors, strace, cli, firmware-images, c]
difficulty: 2
status: draft
verified: "broken tree: make test fails, make run reports 240 of 300 images unreadable; with solution/ applied make test passes (gcc 13.3 and clang 18.1, Linux x86-64). strace/valgrind output in the solution captured on Linux; not run on macOS."
updated: 2026-12-23
---

# The image scanner that gives up on large archives

## Scenario

Your team keeps every firmware release it has ever shipped in one directory on the build
server: the *release archive*, one `rel-NNNN.fwi` file per release. A small command-line tool,
`fwscan`, runs every night over that directory. It checks each image (magic, header CRC,
length, payload CRC) and mails a report, so that bit rot on the storage is noticed before
somebody needs an old image for a recall.

The ticket that landed on your desk:

> **fwscan: nightly report full of "UNREADABLE" since the 1.9 release series**
>
> Since about three weeks the nightly report lists a few dozen images as
> `UNREADABLE: Too many open files`, always the ones at the end of the list, and the number
> grows by one with every release we add. The files are fine: `fwscan` on a directory that
> contains only the "unreadable" ones reports them all ok, and `sha256sum` agrees with the
> release notes.
> Ops raised the descriptor limit for the job from 1024 to 4096 and the report is clean
> again. They are asking — fairly — why a tool that looks at one file at a time needs more
> than a thousand descriptors, and whether we are going to ask for 8192 next year.
> Somebody ran it under valgrind on a 50-image directory: no errors, "definitely lost: 0
> bytes".
> The tool has not been touched in two years apart from the early length check (reject an
> image whose header length disagrees with the file size before reading all of it), which
> went in last spring and has worked fine since.

## What you observe

`make run` builds a 300-image archive and runs the nightly command with the descriptor limit
lowered to 64, which shows in a second what the server shows after a thousand images:

```
$ make run
build/mkarchive build/archive 300
mkarchive: 300 images written to build/archive
--- nightly job: fwscan -q archive > nightly.log (descriptor limit 64) ---
exit status: 1
--- first 6 and last 3 lines of nightly.log ---
rel-0041.fwi           BAD PAYLOAD CRC
rel-0061.fwi           UNREADABLE: Too many open files
rel-0062.fwi           UNREADABLE: Too many open files
rel-0063.fwi           UNREADABLE: Too many open files
rel-0064.fwi           UNREADABLE: Too many open files
rel-0065.fwi           UNREADABLE: Too many open files
  [...]
rel-0299.fwi           UNREADABLE: Too many open files
rel-0300.fwi           UNREADABLE: Too many open files
300 image(s): 59 ok, 240 UNREADABLE, 1 BAD PAYLOAD CRC
```

(`-q` prints only the images that are not ok.) The archive really contains five damaged
images — three with a flipped payload bit, two cut short — and 295 good ones.

```
$ make test
build/test_scan
ok   test_single_image_verdicts
ok   test_scan_reports_every_image_in_name_order
    after scanning 150 images: 306 file(s) open through fio (before: 156), lowest free descriptor 309 (before: 159)
    FAIL tests/test_scan.c:237: files_after: expected 156, got 306
    FAIL tests/test_scan.c:238: fd_after: expected 159, got 309
FAIL test_scan_gives_back_what_it_took
    6 of 7 single image checks left a file open
    FAIL tests/test_scan.c:271: left_open: expected 0, got 6
FAIL test_one_check_gives_back_what_it_took
    pass 1: scan_directory failed: Too many open files
    FAIL tests/test_scan.c:295: result: expected 0, got -1
FAIL test_archive_larger_than_descriptor_limit
52 check(s), 4 failure(s)
make: *** [Makefile:53: test] Error 1
```

## Your task

1. Show, with a tool and not by reading the source, how many descriptors `fwscan` holds while
   it runs and which files they belong to.
2. Find the call that acquires a descriptor and never gives it back, fix it, and get
   `make test` to pass. After the fix `make run` must report `295 ok, 2 BAD LENGTH,
   3 BAD PAYLOAD CRC` with the limit still at 64.
3. Explain the valgrind result in the ticket: why "definitely lost: 0 bytes" was true and
   still told the team nothing.

## Rules

- You may edit `src/image.c`, `src/scan.c`, `src/crc32.c` and `src/main.c`.
- Do not edit `tests/`, `kit/`, `tools/`, `include/` or the `Makefile`. Raising the
  descriptor limit is what Ops already did; it is not a fix.
- Verdicts, their order in the report and the output format must not change.
- No help from an AI. `hints.md` exists; open one hint at a time.
- `solution/` is for afterwards.

## How to run

```
make                      # build into build/
make run                  # 300-image archive, descriptor limit 64
make test                 # exit status 0 only when the defect is fixed
make clean
build/mkarchive <dir> <n> # write n images into an existing directory
build/fwscan [-q] <dir>   # exit status 0: all ok, 1: some image not ok, 2: cannot scan
```

Host only (Linux or macOS, gcc or clang); the code uses POSIX calls (`opendir`, `getrlimit`).
All files are opened through `kit/fio.h`, a thin wrapper around `fopen`/`fclose` that keeps a
list of open files; memory comes from `kit/memtrack.h`. Read both headers before you start.

Tools worth knowing here: `strace` (Linux) or `dtruss`/`lsof -p <pid>` (macOS),
`ls -l /proc/<pid>/fd` (Linux), `valgrind --track-fds=yes` (Linux), gdb.

## What you will practise

- Treating descriptors as a resource with the same life-cycle rules as heap memory.
- Reading a system-call trace: pairing every `open` with its `close`.
- Knowing what a memory-leak checker can and cannot see.
- Finding the acquisition site with a debugger once you know *what* leaks.
