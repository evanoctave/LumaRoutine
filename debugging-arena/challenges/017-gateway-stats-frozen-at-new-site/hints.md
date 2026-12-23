# Hints — dbg-017

Open one hint at a time.

## Hint 1

Two configurations with the same statements behave differently, so the defect depends on
*history*: on what had already happened when each statement was applied. Do not stare at the
statistics code. Run the failing case under a memory checker and read the whole report:
`make test` (the tests are built with AddressSanitizer), `make SAN=1 run`, or
`valgrind build/gwstats data/site_b.conf data/capture.txt`. An ASan heap report has three
parts — *where the bad access happened*, *where that memory was freed*, *where it was
allocated*. Which function appears in the second part, and is that surprising?

## Hint 2

Nobody calls `free()` on the channel records while the gateway runs, and yet the report says
the memory was freed — by `realloc`. Find out when that call happens: put a breakpoint on
`gw_add_route` in gdb (`run data/site_b.conf data/capture.txt`), print `gw->reg.items` each
time it stops, and watch for the stop where the value changes. Count how many channels exist
at that moment and compare with `REG_INITIAL_CAPACITY`. Why are channels 9 and 10 fine?

## Hint 3

When the registry grows, `realloc` is allowed to move the whole array to a new address; the
old block is then gone, together with every address inside it. Look at what a route stores
(`route_t` in `src/gateway.c`) and at the moment it obtains that value (`gw_add_route`). In the
factory file every route is created after the last channel; in the generated file eight routes
are created *before* the growth. The repair is to make a route remember something about its
channel that is still true after the array has moved — or to make sure channel records never
move.
