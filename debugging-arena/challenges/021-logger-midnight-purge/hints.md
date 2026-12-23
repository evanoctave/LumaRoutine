# Hints - dbg-021-logger-midnight-purge

Read one hint, work for ten minutes, then read the next one only if you are stuck.

## Hint 1

The report gives you a block number, a size and an offset, but not a source line. A debugger
does: run `gdb ./build/logdemo`, type `run`, and when it stops on the SIGSEGV ask for a
backtrace (`bt`). Alternatively `make SAN=1 run` lets AddressSanitizer print the line.

## Hint 2

You now know *which statement* touched the freed block. The more useful question is: which
block is it, and who freed it? `sizeof(struct seg)` on a 64-bit machine is 48, and offset 40
is one particular field (`ptype /o struct seg` in gdb lists the offsets). To see who freed
block #2: `break main`, `run`, `set var mem_watch_serial = 2`, `break mem_watch_hit`,
`continue` twice, `bt`.

## Hint 3

The use and the free are in the same function, a few lines apart, inside one loop. Walk
through one iteration by hand for a segment that gets removed and write down, in order,
every expression that reads something from `*s`. Do not forget the parts of a `for`
statement that are not inside the braces. Then compare with how `segstore_enforce_quota()`
and `segstore_destroy()` walk the same list.
