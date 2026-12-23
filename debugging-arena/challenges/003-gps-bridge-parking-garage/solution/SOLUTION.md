# Solution - The tracker that dies in the parking garage

Tool output below was captured on Linux x86-64 with gcc 13 and gdb, using the Makefile's
default flags (`-O0 -g`). Addresses differ between machines.

## 1. Reproduce and compare

`make run` crashes after the record for 16:42:14. The next line of the capture is the first one
without a satellite fix:

```text
$GPGGA,164215.00,,,,,0,00,99.99,,,,,,*63
```

The bench by the window never lost the sky, so Monday's test never produced such a line.

## 2. Backtrace

```console
$ gdb --args build/gpsbridge data/garage-2026-12-08.nmea
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
(gdb) bt
#0  0x00007ffff7c5445f in __GI_____strtol_l_internal (nptr=0x0, endptr=0x0, base=10, ...) at ../stdlib/strtol_l.c:304
#1  0x00005555555553f8 in to_long (field=0x0) at src/nmea.c:38
#2  0x00005555555555f8 in parse_gga (body=0x7fffffffb320 "GPGGA", out=0x7fffffffb3c0) at src/nmea.c:85
#3  0x0000555555555a9d in nmea_parse (sentence=0x7fffffffb490 "$GPGGA,164215.00,,,,,0,00,99.99,,,,,,*63\r\n", ...) at src/nmea.c:170
#4  0x0000555555555cfb in bridge_feed (...) at src/bridge.c:40
#5  0x0000555555555fca in main (argc=2, argv=0x7fffffffb6c8) at src/main.c:33
```

`strtol` got a NULL pointer. The interesting frame is number 2:

```console
(gdb) frame 2
(gdb) info locals
time_s = 0x7fffffffb326 "164215.00"
lat = 0x7fffffffb334 "0"
ns = 0x7fffffffb336 "00"
lon = 0x7fffffffb339 "99.99"
ew = 0x0
quality = 0x0
sats = 0x0
hdop = 0x0
alt = 0x0
```

This is the decisive output. `lat` holds the quality field, `ns` the satellite count and `lon`
the HDOP. The empty fields have disappeared, everything after them has moved left, and the last
five variables got nothing.

AddressSanitizer (`make SAN=1 run`) reaches the same frames without a debugger:

```text
src/nmea.c:38:12: runtime error: null pointer passed as argument 1, which is declared to never be null
==13611==ERROR: AddressSanitizer: SEGV on unknown address 0x000000000000
    #3 0x56342466a8a3 in to_long src/nmea.c:38
    #4 0x56342466ab91 in parse_gga src/nmea.c:85
```

## 3. Root cause

`strtok` treats a run of delimiters as one delimiter and never returns an empty token (C11
7.24.5.8: it first skips all characters that are in the delimiter set). It splits words; it
cannot split positional records. NMEA keeps the position of every field by sending empty
fields, so `,,,,,` must yield four empty strings and yields nothing.

The comma count check in `nmea_parse` is correct and passes, which gives a false sense that
"there are enough fields". It counts separators, `strtok` counts non-empty words.

The same defect also corrupts data without crashing. A sentence with only one or two empty
fields (a stationary RMC with no course) still returns enough tokens for the early variables,
and the date is read as the course. That is why `make test` reports wrong values as well as
crashes. It also explains the server team's question: a no-fix GGA never survived long enough
to become a `NOPOS` record.

## 4. The fix

`solution/src/nmea.c` replaces `strtok` with `next_field`, which cuts at the next comma with
`strchr`, returns an empty string for an empty field, and returns an empty string (never NULL)
when the input is exhausted. The existing conversion helpers already read `""` as 0, which is
what the header promises.

### The tempting wrong fix

`if (quality == NULL) return NMEA_ERR_FORMAT;` or a NULL-tolerant `to_long` removes the crash.
The fields are still shifted: the tracker would report HDOP as longitude in some sentences, and
reject every no-fix sentence although the header says they are valid. A NULL check is the right
answer when a lookup legitimately finds nothing; here the NULL is a symptom of a wrong parser.

### Alternatives

- `strsep` keeps empty fields, but it is a BSD/GNU extension, not C11.
- Index the fields once into an array (`const char *field[20]`) and address them by number.
- Parse with `strcspn` without modifying the buffer, passing (pointer, length) pairs around.

## Prevention

- Coding rule: never use `strtok` for positional formats (CSV, NMEA, AT responses). It also
  keeps hidden static state, so it is unsafe to nest or to share with an interrupt or thread.
- Review question: "What does this parser do with an empty field? With a missing last field?"
- Test: keep a no-fix capture in the test data. Field captures taken only in good conditions
  never exercise the sparse form of the protocol. Fuzz by blanking each field in turn.
- Static analysis: clang-tidy `concurrency-mt-unsafe` flags `strtok`; a project-wide ban list
  (for example `#pragma GCC poison strtok`) is cheap and catches it at compile time.
