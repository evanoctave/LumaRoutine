# Hints - The log header the analysis script cannot read

Read one hint, then go back to the code for at least ten minutes before you read the next.

## Hint 1

Do not start in the source. Start with the evidence: the two extra bytes are `0xE8 0x03`.
Read them as a little-endian number. Does that number appear anywhere in the configuration of
the channel whose name they follow? Now do the same for the other failing header in the test
output (`\xE4\x0C`).

## Hint 2

Run `build/chamberlog` under a debugger, stop in `dl_format_header`, and look at the channel
record that prints wrongly: `print dl->ch[1]`, `ptype dl_channel_t`, `x/20xb &dl->ch[1]`.
Compare it with `dl->ch[0]`, which prints correctly. Count the characters of both names and
compare with the size of the member that stores them. What does a C string need that one of the
two records does not have?

## Hint 3

The header is printed correctly from what is stored; what is stored is wrong. Only one function
writes a channel record. In it, one library call copies the name. Open its manual page
(`man 3 strncpy` on Linux/macOS) and read the paragraph about what happens when the source is
at least as long as the size you pass. Then decide what the documented contract in
`include/datalog.h` ("names longer than `DL_NAME_MAX - 1` characters are truncated") requires
the stored bytes to look like.
