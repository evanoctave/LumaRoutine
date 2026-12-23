# Hints

## Hint 1
Do not read the code first. Start `build/gateway`, wait until the status lines stop, then
attach with `gdb -p <pid>` and run `thread apply all bt`. (If Linux refuses the attach, run
the program under `gdb build/gateway` and press Ctrl-C once it is stuck.)

## Hint 2
Every thread is waiting in `pthread_mutex_lock`. For each one write down two things: which
mutex it wants, and which mutexes the functions *below it on the same stack* already hold.
On glibc, `p some_mutex.__data.__owner` gives the thread id (the LWP number that
`info threads` shows) of the current holder.

## Hint 3
Two of the threads explain all the others. Each of them holds the thing the other one is
asking for. Write down, for each of the two modules, in which order a thread can come to
hold both locks.

## Hint 4
Pick one order for the two locks and make every path obey it. The path that is easiest to
change is the one in the transmit side that reports a delivery back to the session module:
ask what it really needs to protect at the moment it makes that call.
