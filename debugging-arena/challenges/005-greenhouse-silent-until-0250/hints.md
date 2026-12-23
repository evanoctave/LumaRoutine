# Hints - The greenhouse controller that dies at ten to three

Open one hint at a time. Try for at least twenty minutes between hints.

## Hint 1

Crash first, explanation second. In the debugger take a backtrace, go to the first real frame
and print the whole structure that the failing line uses. One member is not what it should be.
Look at its raw bytes as two 32-bit numbers: `x/2dw &...`. Do you know those numbers?

## Hint 2

Something wrote there earlier. Restart, stop in `main` after the devices are initialised, and
set `watch -l` on the damaged member. Let the program run: gdb stops at each write, long
before the crash. Take a backtrace there.

## Hint 3

At the watchpoint, look at the arguments of the parser frames: compare the address in `rule`
with the address of the thing that got damaged. Then read every call that receives a
`void *` and ask, for each, what type of pointer the address you pass really points to.
