# Solution: checksum errors from one pump station

## Investigation

**1. Sort the facts.** Only one channel fails, and it is the one with the longest label. The
counter `queued` is only ever `++`, so a value of 658741 means another write hit it. Printed
in hex it is `0x000A0D35`; in little-endian memory that is the bytes `35 0D 0A 00`, which is
`'5' '\r' '\n' '\0'`: the tail of a sentence.

**2. Watch the victim.**

```
$ gdb -q -batch -ex 'break uplink_queue_reading' -ex run -ex 'delete 1' \
      -ex 'watch -l u->queued' -ex continue (repeated) -ex bt ... build/gwsim
Old value = 6
New value = 7
uplink_queue_reading (...) at src/uplink.c:104
104	    return UPLINK_OK;

Old value = 7
New value = 52
uplink_queue_reading (u=0x555555558040 <uplink>, r=0x7fffffffb640, now_ms=10000) at src/uplink.c:93
93	    s->text[len++] = '\r';
#0  uplink_queue_reading (...) at src/uplink.c:93
#1  0x0000555555555435 in main () at src/main.c:69
(gdb) print n
$1 = 54
(gdb) print len
$2 = 57
(gdb) print (u->head + u->count) % 8
$3 = 7
(gdb) print r->channel
$4 = 0x55555555604a "INLET_PRESSURE_AFTER_STRAINER"
(gdb) print (char*)&u->queued - s->text
$5 = 56
```

`s->text` is 48 bytes, yet `len` is past 56. The write of the second checksum digit (value 52,
the character `'4'`) landed on `queued`, which sits 56 bytes after the start of the last slot.

**3. Ask the sanitizers.** `make SAN=1 run`:

```
src/uplink.c:90:12: runtime error: index 54 out of bounds for type 'char [48]'
src/uplink.c:91:12: runtime error: index 55 out of bounds for type 'char [48]'
...
src/uplink.c:95:12: runtime error: index 59 out of bounds for type 'char [48]'
```

That report comes from UBSan's array-bounds check. A build with only `-fsanitize=address`
reports nothing for `make run`: every byte written is still inside the `uplink_t` object, and
AddressSanitizer puts its red zones around objects, not between the members of a struct.

## Root cause

`snprintf(buf, size, ...)` stores at most `size - 1` characters plus a terminator, but returns
the number of characters the complete output *would* have had (C11 7.21.6.5). The code used
that return value as the number of characters stored:

```c
size_t len = (size_t)n;
if (len == 1u + UPLINK_BODY_MAX) { u->truncated++; }
```

For a body that fits, both numbers are the same, so every short label works. For a long one,
`len` points past the data that was written: the trailer lands beyond the slot (in the next
slot, or for the last slot in the queue's counters), the checksum covers bytes that were never
formatted, and `uplink_peek` reports a length that includes stale bytes. The truncation test
`==` also explains `truncated=0`: it only matched a body that was exactly full, which is not a
truncation at all.

Writing past the end of `text` is undefined behaviour even though the bytes belong to the same
struct.

## Fix

Compare against the capacity and clamp:

```c
if (len > 1u + UPLINK_BODY_MAX) {
    len = 1u + UPLINK_BODY_MAX;
    u->truncated++;
}
```

`len` is now the number of characters really in the buffer. The clamp leaves room for the five
trailer characters and the terminator: `42 + 5 + 1 = 48`.

Alternatives: take `strlen(s->text)` after the call and compare `n` with it to detect the cut;
or write a small `append` helper that returns the stored length and a truncation flag.
Enlarging `UPLINK_TEXT_MAX` only moves the failing label length (and breaks the modem packet
limit).

## Prevention

- Coding rule: the result of `snprintf` is a *wanted* length. It must be compared with the
  buffer size (`n >= size` means cut) before it is used as an index, offset or length.
- Review question: "what is `len` here if the output did not fit?"
- Test: exercise every variable-length input from below the limit to well above it.
- Tools: keep UBSan (`-fsanitize=bounds`) in the test build next to ASan.
  `-Wformat-truncation` cannot help here, because the string lengths are not known at compile
  time.
