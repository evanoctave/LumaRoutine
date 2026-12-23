# Hints - The daemon that never comes up on a fresh install

Open one hint at a time. Try for at least ten minutes between hints.

## Hint 1

Start in the debugger, not in the source: `gdb --args build/hubd --check conf/minimal.conf`,
then `run` and `bt`. Look at the faulting line and print the pointer it uses. Notice that the
pointer is not NULL and not garbage: `x/s` on it shows a perfectly sensible string. So the
question is not "why is this pointer bad" but "why may this program not do *this* to *that*
address".

## Hint 2

Ask the operating system what kind of memory the address is in. In gdb: `info proc mappings`
(on Linux; or `cat /proc/<pid>/maps` from another terminal), and find the line whose range
contains the address. Compare its permission column with the one for the heap and the stack.
`make SAN=1 run` gives you a second opinion: read the line that says what kind of access
caused the signal.

## Hint 3

Now find out how a string in that region ended up as the argument. Go up the backtrace
(`up`), print the whole configuration structure (`print *cfg`) and compare the addresses of
the string members with each other: one of them points into the heap, the others do not.
Which of the two configuration files in `conf/` produces which kind? Then read the contract
of the helper in `include/endpoint.h`, word by word, and ask who is breaking it.
