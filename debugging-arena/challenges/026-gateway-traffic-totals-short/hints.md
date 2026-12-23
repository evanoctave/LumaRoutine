# Hints — The gateway that under-counts its own traffic

Read one hint, then go back to the code for at least ten minutes before reading the next.

## Hint 1

Collect the facts first. One worker: exact. Four workers: short, never too high, a different
amount each run. `-O0` changes the numbers but does not repair them. What do those four
facts rule out (the decoder? the generator? the optimiser?) and what kind of bug produces a
*different* wrong answer on every run of the same input?

## Hint 2

There is a tool that finds this class of bug mechanically. Build the load generator with
`make clean && make TSAN=1` and run a *small* load: `build/gwsim 2 2000`. Read the first
report slowly: it names two threads, two source lines and one variable.

## Hint 3

Look at the disassembly of the function the report points at
(`objdump -d --no-show-raw-insn build/gwsim`, find `gw_stats_on_frame`). Locate the
instruction that reads the frame counter and the instruction that writes it back. Now imagine
a second core executing the same function for the same link between those two instructions.
What value does each core write?

## Hint 4

`src/gw_stats.c` already owns a lock. List which functions take it and which do not, and ask
of each one that does not: how many threads can be inside it at the same time, and is every
one of its updates a single indivisible step? The repair is confined to that one file.
