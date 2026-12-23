# Hints

## Hint 1
Stop it in gdb and look at three things: the source line, `x/i $pc`, and the mapping that
contains `$sp` (`info proc mappings`). Then compare the sizes that work with the size that fails.

## Hint 2
The stack is 65536 bytes and there is no recursion. So one frame, or a few, must be very large.
`gcc -fstack-usage -Iinclude -c src/frame.c` lists the frame size of every function. Read the last
column too.

## Hint 3
One function's frame is `dynamic`. What decides its size? Where does that value come from, and
has anything checked it against the bytes that really arrived at that point?

## Hint 4
`frame_decode` needs somewhere to put the unstuffed body. A buffer big enough for any frame
already exists, and unstuffing never produces more bytes than it has consumed.
