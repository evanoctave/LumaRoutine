# Hints — The image scanner that gives up on large archives

Open one hint at a time. Try for ten minutes between hints.

## Hint 1

`Too many open files` is `EMFILE`: the *process* has reached its limit of open descriptors
(`ulimit -n`). It says nothing about the file being opened; the file named in the message is
merely the first one that did not fit. So stop looking at `rel-0061.fwi` and look at what
the process is still holding from the sixty files before it.

## Hint 2

Watch the descriptors instead of guessing. On Linux:

```
strace -e trace=openat,close build/fwscan -q build/archive 2>&1 | less
```

Follow one image through the trace: how many times is it opened, how many of those are
closed, and what happens to the descriptor numbers from one image to the next? (`strace -c
-e trace=openat,close ...` gives the totals.) Without strace: stop the program in gdb just
before it prints the summary (`break main.c:57`) and `call fio_dump_open(stdout)`, or look
at `/proc/<pid>/fd` / `lsof -p <pid>`.

## Hint 3

Every image is opened twice and closed once. The handle that survives is always the *first*
of the two (odd serial numbers in `fio_dump_open`). Let gdb tell you who makes that first
open: `break fio_open`, `run`, `bt`.

## Hint 4

The first open happens in `file_size()` in `src/image.c`. Go through that function exit by
exit — it has five — and write next to each one what happens to `file`. The exits that
handle errors were written with care.
