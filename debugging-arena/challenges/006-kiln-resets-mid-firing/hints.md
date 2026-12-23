# Hints — The kiln controller that resets mid-firing

Open one hint at a time. Try for ten minutes between hints.

## Hint 1

Do not start by reading code. Start by making the symptom depend on something. The simulator
takes two numbers; change one at a time and watch the `blocks` column. What does the growth
follow — the hours, the number of lines, or something else in the table? Divide `blocks` by
that column and see whether the ratio is constant.

## Hint 2

Now find out *what* the surviving blocks are. `kit/memtrack.h` has a function that lists every
live block with its size and first bytes; you can call it from gdb when the test program has
finished its work (`break check_report`, `run`, `call mt_dump_live(stdout)`). Look at the
sizes and contents: they come in groups. Which object is one group, which of its parts are
present, and which part is missing from every group? That tells you how far the decoder got
before it dropped the object.

On Linux, `make clean && make SAN=1 && build/firing_sim 1 50` (LeakSanitizer) or
`valgrind --leak-check=full build/firing_sim 1 50` gives you the allocation call stack of the
lost blocks. Remember what such a stack is: the place where the block was *born*, not the
place where it should have died.

## Hint 3

The blocks are command objects that were completely decoded — zone, parameter, unit all
present, the temporary value string already freed — and then not delivered to anyone. Not
every rejected line leaves one behind: compare the per-status counters
(`link_count(link, status)`) with the number of lost objects, or stop in gdb at the
allocation of one lost block (`MT_BREAK_SERIAL=<serial>`, `break mt_breakpoint`) and `finish`
out of `cmd_parse` to see which status that sentence ended with.

## Hint 4

Read `cmd_parse()` in `src/cmd.c` from the first allocation to the end and list every way the
function can leave after that allocation. For each exit, answer: who owns the command object
now? One exit answers "nobody". It is the newest piece of code in the function.
