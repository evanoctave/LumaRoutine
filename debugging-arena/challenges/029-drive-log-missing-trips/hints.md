# Hints: The black box that loses a trip now and then

## Hint 1

"The ring is correct" and "the program uses the ring correctly" are two different claims. Read
the first comment of `include/evring.h` and write down what it requires of its callers.

## Hint 2

Do not answer "who calls this?" by reading alone: some calls go through a function pointer. In
gdb, `break evring_push`, `run`, then `bt`, `continue`, `bt`, several times over. Note the
thread number in each stop. `make TSAN=1` is another way to the same information.

## Hint 3

Follow a fault from the supervisor thread all the way down, including what the fault table does
after it releases its mutex.

## Hint 4

Two threads run `evring_push` on one ring. Take its body one statement at a time and let both
execute it with the same value of `head`. Then decide where to restore the ring's assumption:
the place where both paths into the ring meet is in `src/recorder.c`.
