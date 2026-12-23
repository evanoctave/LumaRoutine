# Hints

## Hint 1

The log tells you which move reported success falsely. Attach gdb and stop in the function
that reports success. Do not stop on every hit: write a breakpoint condition that is true only
when the report makes no sense for the record it was given (compare the record's fields with
what `motion_start` and `motion_poll` guarantee).

## Hint 2

You now have a success callback running for a move that never began to settle. Print the
record, the encoder position and the tick. Then ask: could this callback have been meant for
whatever occupied that memory a moment earlier? Records are few and reuse is immediate.

## Hint 3

Go up one frame, into the timer service. Stop there when more than one callback is due in the
same tick and look at every one of them, its argument, and the state of the timer it came from.

## Hint 4

`soft_timer.h` makes a promise about `timer_stop`. Consider a callback that stops a second
timer which expires in the very same tick, and follow what `timer_tick` has already done with
that second timer by then.
