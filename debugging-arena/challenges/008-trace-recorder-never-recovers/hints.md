# Hints -- The trace recorder that never recovers

Open one hint at a time. Try for ten minutes between hints.

## Hint 1

The colleague's bench test never ran out of memory, so it never executed the code that matters.
Reproduce with your own capture lengths (`build/scope_session 2000 50000 2000`) and watch the
`heap used` column. How much should an idle recorder hold, according to `include/trace.h`?

## Hint 2

Ask the allocator what is still alive. In gdb, stop in `trace_destroy`, `finish`, then
`call mt_dump_live(stdout)`. After the recorder is destroyed the list should be empty. Look at
the sizes of what remains: they are not random. Which operation in the recorder produces blocks
of those sizes?

## Hint 3

Follow one failing allocation through, line by line, with a conditional breakpoint on the
capacity at which the first capture dies. Write down every pointer to a heap block before the
call and after it. Read what `memtrack.h` promises for a failed resize (the C library promises
the same).

## Hint 4

It is in the function that grows the buffer. When the resize fails, ask who owns the old block
and where its address is stored one statement later.
