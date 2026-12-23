# Hints — The data logger that stops recording

Open one hint at a time. Try for at least ten minutes between hints.

## Hint 1

A process that is alive, uses 0 % CPU and makes no progress is *waiting* for something. Do
not read the source yet. Start `build/logger` in the background, wait until the output
stops, attach a debugger (`gdb -p <pid>`) and ask every thread where it is:
`thread apply all bt`. Write down, for each of the four threads, the innermost function of
*this project* in its stack.

## Hint 2

All four threads are asking for the same thing. Something that everybody waits for and
nobody gets is being held by someone. On Linux/glibc a `pthread_mutex_t` records the kernel
thread id (LWP) of its holder: select a frame that has `log` in scope and
`print log->lock.__data.__owner`, then compare the number with the LWP column of
`info threads`. What is strange about the answer?

## Hint 3

The holder is itself waiting for the lock, and its stack shows only *one* call into the
record log. So the lock was not taken twice in a nested way: it was taken by an **earlier**
call that has already returned, and it was never given back. The console tells you which
call that was - look at the last two lines printed before the freeze, and at which return
code that call produced.

## Hint 4

In `reclog_append()`, list every `return` that comes after `pthread_mutex_lock()`. There are
three. For each one, walk backwards and check what happened to the lock on that path.
