# Hints - The release tool that asks for a file nobody built

Read one hint, then go back to the tool for at least ten minutes before you read the next.

## Hint 1

Look at the wrong paths as data. What exactly is appended to `out/boot/bl2.bin`, and to
`dist/fpga/top_rev_c2.bit`? Where else in the output does that text appear? Then count the
characters of every *correct* and every *wrong* path in both runs and write the numbers next to
them. `make test` gives you 42 more examples ("dir length", "file length").

## Hint 2

All strings of the tool live back to back in one buffer (`include/arena.h` says how blocks are
sized). A path that is printed too long has lost its terminating `'\0'`. Was it never written,
or was it written and destroyed later? A debugger answers that in two minutes: stop when
`path_join` returns (`finish`), look at the returned string with `x/s` and at the bytes behind
it with `x/24cb`, then set a watchpoint on the byte that holds the terminator
(`watch -l *(char *)(<address>)`) and `continue`.

## Hint 3

The watchpoint fires in perfectly correct code that is filling *its own* block. So the
terminator of the path was sitting in memory that the path did not own. In `src/path.c`,
compare the number of bytes `path_join` asks the arena for with the number of bytes it then
writes - count the writes one by one for `dir = "out"`, `rel = "boot/bl2.bin"`. Then explain
why most paths survive anyway (what does the arena do with a request of 19 bytes?).
