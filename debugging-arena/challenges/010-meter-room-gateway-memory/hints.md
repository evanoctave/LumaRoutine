# Hints -- The poller that only grows in one building

Open one hint at a time. Try for ten minutes between hints.

## Hint 1

Compare columns in `make run`. Which counter rises together with `live-blocks`, and by how many
blocks per unit? Then ask how the colleague's bench test differs from the site: not the meter,
the polling period compared with the time three attempts take.

## Hint 2

Stop in gdb right after the operation that the counter points to, and print the
`shared_ptr` to the request. After that function returns, how many owners should the request
have? How many does it report?

## Hint 3

Find the other owner in memory: `find /g <heap start>, +<length>, request._M_ptr`
(`info proc mappings` shows the heap). Compare the hits with `call alloc_count_dump()` to see
which live block each one is in (hits outside every live block are stale leftovers). Then ask
the same question about that block: who points to it? Keep going until you return to a block
you have already seen.

## Hint 4

A closure that lives inside a `std::function` which it co-owns can only be released by someone
emptying that function. List every path on which a request ends, and check which of them do.
