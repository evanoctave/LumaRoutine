# Hints

## Hint 1
Run it under gdb. The line that faults is correct code working on bad data. Print the pointer it
is using, then look at that pointer's bytes as characters (`x/8cb &head`).

## Hint 2
Free blocks hold the allocator's own links. Find out where the free blocks are and set a
watchpoint on a link inside one of them (`watch *(void**)address`), before the crash happens.
The backtrace at the moment it changes names the writer.

## Hint 3
The writer is allowed to store a record only after a size check. Print the value that check
compared, next to the three lengths it was computed from. Do the arithmetic yourself.
