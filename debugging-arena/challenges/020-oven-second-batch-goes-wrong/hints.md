# Hints

## Hint 1
The recipe is intact and the trim is zero, so look at the working copy in RAM. Start
`make debug`, attach gdb, and stop inside `cure_run()` on the second batch
(`break cure_run`, `ignore 1 1`, `continue`). Check the copy right after it is made, then ask
the CPU to tell you who writes to the stage that goes wrong.

## Hint 2
Set the watchpoint on a fixed address (`print $sp`, work out the element once, then
`watch *(int *)0x...`), not on an expression containing `$sp`. When it fires, read the whole
backtrace, including what is below `<signal handler called>`. Then `print s_ramp_timer` and
compare `ctx` with the address of the thing you are watching.

## Hint 3
The pointer in that timer was handed over by a function that has long since returned. List every
path by which it can return after starting the timer, and check what each path does on the way
out. Which of those paths does a hot chamber take?
