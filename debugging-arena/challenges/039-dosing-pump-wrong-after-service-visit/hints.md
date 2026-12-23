# Hints

## Hint 1
The values are wrong after the report, not before. Which variable is wrong, and what is its
address? A hardware watchpoint on it (`watch s_status.total_x10` in gdb, connected to
`make gdb-server`) stops at the instruction that changes it.

## Hint 2
When the watchpoint fires, note the address in `$sp` and the address of the object the writing
function is filling. Compare both with `&_ebss` and `&_estack`.

## Hint 3
Read the RAM part of `build/app.map` and the line `_min_stack_size = ...` in `linker.ld`. What
exactly does the linker verify with that number, and what does it not know?

## Hint 4
`make` accepts extra flags on a single file: compile `src/report.c` with `-fstack-usage` and set
the largest number against the space between `_ebss` and `_estack`. The report does not need to
exist in one piece before it is sent.
