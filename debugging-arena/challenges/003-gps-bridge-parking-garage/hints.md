# Hints - The tracker that dies in the parking garage

Open one hint at a time. Try for at least ten minutes between hints.

## Hint 1

Run the failing capture under gdb and take a backtrace. The innermost frame is inside the C
library, which is almost certainly not where the bug is. Walk outwards with `frame N` to the
first frames that are yours and look at the arguments.

## Hint 2

Select the frame of the function that splits the sentence into fields and run `info locals`.
Put the raw sentence (visible in an outer frame) next to it and match each variable to the
field it is supposed to hold, counting commas with your finger. Do the values sit where they
belong?

## Hint 3

Read `man 3 strtok`, the paragraph about two or more contiguous delimiter characters. Then
read the file comment in `include/nmea.h` about what a receiver sends when it has no fix.
Checking the pointers for NULL would stop the crash; run `make test` to see why that is not
enough.
