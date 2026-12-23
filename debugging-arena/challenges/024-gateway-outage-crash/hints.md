# Hints

## Hint 1

The historian is where the damage is found, not where it is done. Every message has a reference
count and only two functions change it. Pick the block that died (note its `seq`) and record
every change to its count, with a short backtrace each time, up to the crash. gdb breakpoints
accept a condition and a list of commands ending in `continue`.

## Hint 2

Count the owners of that message just after `gw_ingest` returns. Then match each later
`msg_unref` to the owner that is giving up its reference. One of them belongs to nobody.

## Hint 3

The crash needs two things at once: an acknowledgement that does not arrive, and something else
that is only true after the outage has lasted a while. Compare the path of a retry when the
uplink backlog has room with the path when it does not.

## Hint 4

Read the ownership rule of the function that puts a message back for a retry, for both of its
return values, and check that the function and its only caller agree on who releases the
message when it returns false.
