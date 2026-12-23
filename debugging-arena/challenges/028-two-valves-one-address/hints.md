# Hints: Two valve nodes, one address

## Hint 1

ThreadSanitizer was silent, and it was right: there is no unsynchronised memory access here.
Do not look for a missing lock. Write down the invariant the table must keep, then look for a
moment when a thread relies on something it learned earlier.

## Hint 2

In gdb, break on the function that records a lease (`break commit`) and run `build/valved`.
Print the slot index and UID at the first two hits, and the slot's contents before the second
one writes it.

## Hint 3

Follow one call of `lease_request` and mark every place where the mutex is released. Which
facts established before such a place are used after it? Ask what a second thread sees in the
table during that time.

## Hint 4

The probe must stay outside the lock. So something in the table has to tell other threads that
a slot is spoken for while its probe is running, or the decision has to be checked again after
the lock is taken back.
