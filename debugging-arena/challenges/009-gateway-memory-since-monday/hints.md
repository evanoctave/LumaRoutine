# Hints -- The gateway that has been growing since Monday

Open one hint at a time. Try for ten minutes between hints.

## Hint 1

Do not start in the code. Start with the numbers: how many blocks per minute, and how many
publishes per minute of which topics? In gdb, stop in `broker_destroy` and
`call mt_dump_live(stdout)` to see what has accumulated.

## Hint 2

Take the serial number of one accumulated block and run with `MT_BREAK_SERIAL=<n>`, with a
breakpoint on `mt_breakpoint`. The backtrace tells you what the block is. Its allocation is not
the bug; its life after that is.

## Hint 3

Set a hardware watchpoint on that message's reference count (`watch -l msg->refs`) and print a
short backtrace at every change until the program ends. Make two columns: who took a
reference, who gave one back. One taker has no partner. What is special about that client?

## Hint 4

Read the ownership rule of `outq_offer()` in `include/outq.h`, then check every `return` in
its implementation against it.
