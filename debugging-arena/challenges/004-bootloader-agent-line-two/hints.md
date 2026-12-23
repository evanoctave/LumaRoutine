# Hints - The loader that dies on the rework bench

Open one hint at a time. Try for at least fifteen minutes between hints.

## Hint 1

`??` at frame 0 means the program counter is in no known function: the CPU was sent there. Do
not study frame 0. Go to frame 1 and see which source line made the call, and what kind of
call it is.

## Hint 2

Take the number in frame 0 and search for it in the program's data. In gdb, `p l->handlers`
and `p/x` are a start; `find` searches a memory range:
`find /w &loader, +sizeof(loader), 0x........`. Which member holds that value, and how did it
get there?

## Hint 3

The optimiser removed `index`, so compute it yourself from the command byte of the last
request in the session (compare it with `enum loader_cmd`). Then check every bound that the
dispatch function tests, and every bound it does not.
