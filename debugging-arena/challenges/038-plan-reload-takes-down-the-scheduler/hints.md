# Hints

## Hint 1
Get a backtrace at the crash and count the levels. Is the depth wrong, or is the depth legal and
something else wrong?

## Hint 2
The harness prints the peak stack use of every passing case. Compare "single plan" with
"includes nested 3 levels". In gdb, `p $sp` in two neighbouring `load_file` frames tells you what
one level costs. Multiply by 17.

## Hint 3
`gcc -fstack-usage -O1 -Iinclude -c src/plan.c` gives the frame sizes. One function is far larger
than its own declarations suggest. Why can a function's frame include another function's locals?

## Hint 4
Look at the scratch buffers used to build an include's name. For how long are they actually
needed, compared with how long they stay allocated?
