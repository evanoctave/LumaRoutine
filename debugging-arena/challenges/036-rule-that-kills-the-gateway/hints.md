# Hints

## Hint 1
Run it under a debugger (`gdb --args ./build/gwsim data/incident-rules.txt`) and look at the
backtrace when it stops. Do not scroll to the end yet: what do you notice about the first
thirty frames? Then ask for `bt -6` to see the other end.

## Hint 2
The faulting instruction is ordinary. Compare the stack pointer (`p $sp`) with the mappings
(`info proc mappings`). What is at that address, and how large is the region above it?

## Hint 3
Something decides how many of those frames exist. Is it a constant in the program, or the
person who typed the rule? The code already has one limit that stops some kinds of long input
(try the negation cases in the test output, which pass). Which construct does that limit not count?

## Hint 4
Follow one `(` through the parser. Count what it allocates from the node pool, and what it
allocates on the stack. The function that handles it needs a bound of its own.
