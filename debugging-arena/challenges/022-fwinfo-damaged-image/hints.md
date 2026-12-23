# Hints - dbg-022-fwinfo-damaged-image

## Hint 1

The abort happens at the *second* release; a backtrace there (`gdb --args ./build/fwinfo
build/samples/bitflip.img`, `run`, `bt`) shows only half of the story. You need the first
release of the same block as well. Either let AddressSanitizer print both
(`make SAN=1 run`), or use the kit: block numbers are stable, so
`break main`, `run`, `set var mem_watch_serial = 5`, `break mem_watch_hit`, then `continue`
and `bt` three times shows the allocation and both releases of block #5.

## Hint 2

Both releases are reached from `fw_image_parse()` while it handles one and the same error.
One of them is in the function that discovered the error, the other in the common cleanup.
Ask of each: at this moment, which variable still holds the address of the block, and will
anybody look at that variable again?

## Hint 3

Compare the error returns inside `load_segment()` with each other: which of them happen
before `seg->data` is assigned, and which after? `fw_image_free()` walks every segment of the
image, including the one that just failed. That also answers the third task: look at where a
truncated file is rejected.
