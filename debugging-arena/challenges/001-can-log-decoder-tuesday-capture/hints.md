# Hints - The CAN log decoder that dies on Tuesday's capture

Open one hint at a time. Try for at least ten minutes between hints.

## Hint 1

Do not read the source yet. Run the failing command inside the debugger and let the program
crash there:

```console
$ gdb --args build/candecode data/rigB-2026-12-01.log
(gdb) run
(gdb) bt
```

The top frame of the backtrace is a line in this project, not in the C library. That line is
where to start.

## Hint 2

On the faulting line, print every pointer that is dereferenced (`print frame`, `print msg`,
`print *frame`). One of them has a value that cannot be dereferenced. Then go one frame up
(`up`) and look at the log line being processed (`x/s line`). Compare its identifier with the
identifiers in the rig A log.

## Hint 3

The pointer comes from a lookup function. Read that function's documentation in
`include/msgdb.h` - in particular the sentence about what it returns when it does not find
anything - and then read what `include/decode.h` promises for exactly that situation. The
decoder has a counter for it that never moves.
