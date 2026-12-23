# Hints

## Hint 1
The `queued` counter is only ever incremented by one. Something else wrote to it. A debugger
can stop the program at the exact moment a given memory location changes.

## Hint 2
In gdb, break in `uplink_queue_reading`, then `watch -l u->queued` and `continue` until the
value jumps by more than one. Look at the backtrace and at every local variable there. A
`make SAN=1 run` build gives a second, independent view.

## Hint 3
Compare the index being written with the size of the array it indexes. Then ask where that
index came from, and check the manual page of the function that produced it: read the
"Return value" section word by word, for the case where the output does not fit.
