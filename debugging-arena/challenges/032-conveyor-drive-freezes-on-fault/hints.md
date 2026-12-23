# Hints — The conveyor drive that freezes on its first fault

One hint at a time; give each at least ten minutes.

## Hint 1

The process is alive and idle, so every thread is blocked somewhere. Reproduce the freeze
with `build/conveyor &`, attach with `gdb -p <pid>` and run `thread apply all bt`. There
are only two threads. For each, note which mutex it waits for (the address appears as
`mutex=` in the frames of `pthread_mutex_lock`).

## Hint 2

Both threads wait for the same mutex. Ask the mutex who owns it
(`print s_lock.__data.__owner` on Linux/glibc) and match the number against the LWP ids in
`info threads`. Then read the backtrace of the owning thread from the bottom up, slowly,
one frame at a time, and for each frame of `drive.c` ask: is the lock held at this point?

## Hint 3

The owner's stack passes through `drive.c` twice: once on the way *in*
(`drive_feedback`), then out into another module, then back *in* through a different
public function. A default `pthread_mutex_t` does not count how often its owner has locked
it; a second lock by the same thread waits for an unlock that only that same thread could
perform.

## Hint 4

The interlock does exactly what the header tells listeners to do, so changing `safety.c`
does not repair the module (the tests use their own listeners). Look at the two places in
`drive_feedback()` where `notify_listeners()` is called and at what is still held there.
What does a listener need from `drive_feedback()` - and can that be handed over as a copy,
so that nothing has to be held while the listener runs?
