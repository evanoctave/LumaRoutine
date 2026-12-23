# Solution - The log header the analysis script cannot read

**Root cause in one sentence:** `dl_add_channel()` stores the name with
`strncpy(c->name, name, sizeof c->name)`, which writes no terminator when the name has
`DL_NAME_MAX` (12) or more characters, so every later use of `c->name` as a string runs past the
array into the next struct member, `scale_micro`.

All output below was captured on Linux x86-64 with gcc 13.3 and gdb 15.1.

## 1. Investigation

### Read the evidence as numbers

```console
$ head -n 1 build/chamber.csv | od -c
0000000   t   _   m   s   ,   d   o   o   r   _   s   w   i   t   c   h
0000020   [   b   o   o   l   ]   ,   c   h   a   m   b   e   r   _   t
0000040   e   m   p 350 003   [   d   e   g   C   ]   ,   c   h   a   m
```

Octal `350 003` is `0xE8 0x03`. As a little-endian 16-bit number that is `0x03E8` = **1000**.
`src/main.c` configures `chamber_temp` with `scale_micro = 1000`. The failing unit test shows
`supply_rail_\xE4\x0C`: `0x0CE4` = **3300**, and that channel is created with scale 3300. The
junk after a name is the channel's own scale. So the name and the scale are being printed as one
string.

The second observation: only `chamber_temp` is affected. `door_switch` (11 characters),
`chamber_rh` (10) and `heater_duty` (11) are fine; `chamber_temp` has 12.

### Look at the record in the debugger

```console
$ gdb -q -batch -ex 'break dl_format_header' -ex run \
      -ex 'print dl->ch[1]' -ex 'print sizeof dl->ch[1].name' \
      -ex 'x/20xb &dl->ch[1]' -ex 'x/s dl->ch[1].name' -ex 'ptype dl_channel_t' build/chamberlog
Breakpoint 1, dl_format_header (dl=0x7fffffffb410, out=0x7fffffffb500 "\f", cap=160) at src/datalog.c:150
$1 = {name = "chamber_temp", scale_micro = 1000, offset_milli = 0, unit = "degC\000", decimals = 2 '\002'}
$2 = 12
0x7fffffffb42c:	0x63	0x68	0x61	0x6d	0x62	0x65	0x72	0x5f
0x7fffffffb434:	0x74	0x65	0x6d	0x70	0xe8	0x03	0x00	0x00
0x7fffffffb43c:	0x00	0x00	0x00	0x00
0x7fffffffb42c:	"chamber_temp\350\003"
type = struct {
    char name[12];
    int32_t scale_micro;
    int32_t offset_milli;
    char unit[6];
    uint8_t decimals;
}
```

Two things to notice:

* `print` shows `name = "chamber_temp"` and looks innocent, because gdb knows the member is a
  12-element array and prints exactly 12 elements. `x/s`, which treats the address as a C string
  the way `sb_puts()` does, shows `"chamber_temp\350\003"`.
* The raw dump shows all 12 bytes of `name` used by letters, immediately followed by
  `e8 03 00 00` - the four bytes of `scale_micro`. There is no `00` inside `name`.

So the formatter is innocent: it prints a "string" that was never terminated. The read stops at
the first zero byte it happens to meet, which is the third byte of 1000 stored little-endian.

### Find who wrote the record

Only `dl_add_channel()` writes a channel. Its copy of the name is

```c
strncpy(c->name, name, sizeof c->name);
```

and the unit, copied by the loop a few lines below, always gets `c->unit[i] = '\0'`.

### What the tools did *not* say

```console
$ make SAN=1 run        # AddressSanitizer + UBSan: no report, same junk in the header
$ valgrind -q --error-exitcode=9 build/chamberlog > /dev/null; echo $?
0
```

Both are silent, and that is expected: the bytes that are read belong to the same `datalog_t`
object. ASan puts red zones *between* objects, not between members of one struct, and Valgrind
only knows about heap blocks and uninitialised bytes. An overrun that stays inside the
enclosing object is invisible to both.

## 2. Root cause

`strncpy(dst, src, n)` is not "a `strcpy` that is safe". Its contract (C11 7.24.2.4, and
`man 3 strncpy`) is: copy at most `n` characters; if `src` is shorter than `n`, pad the rest
with null characters; **if `src` has `n` or more characters, no null character is written**.
It was designed for fixed-width, not-necessarily-terminated fields such as old directory
entries.

With `n == sizeof c->name == 12`:

| name | length | what is stored in `name[12]` | terminated |
|---|---|---|---|
| `temp` (old config) | 4 | `temp` + 8 × `\0` | yes |
| `door_switch` | 11 | 11 letters + `\0` | yes |
| `chamber_temp` | 12 | 12 letters | **no** |
| `supply_rail_voltage` | 19 | first 12 letters | **no** |

That is the answer to "why did the old configuration work": every old name was shorter than 12
characters. The bug has been in the file since it was written; the rename only produced the
first input that reaches it.

Once the terminator is missing, `sb_puts(&sb, c->name)` and `strncmp()` in
`dl_find_channel()` read `name[12]`, `name[13]`, ... - out of bounds of the array, which is
undefined behaviour in C. In practice the next member follows directly (`name` is 12 bytes,
`int32_t` needs 4-byte alignment, so there is no padding), and the read continues through
`scale_micro`, then `offset_milli`, then `unit` until a zero byte turns up. With scale 1000 it
stops after two bytes; the test `test_every_scale_keeps_the_header_clean` shows what happens
with other numbers: scale 1 000 000 = `0x000F4240` appends `@B\x0F` (two of them printable!),
scale 10 = `0x0A` puts a newline into the middle of the header, and scale -1 with offset -273150
has no zero byte in eight bytes, so the header reads on into `unit`.

On a big-endian machine 1000 is stored `00 00 03 E8`, the first byte after the name is zero,
and the same source would appear to work. The symptom depends on byte order, on the configured
numbers and on the member order of the struct - the defect does not.

## 3. The fix

`solution/src/datalog.c`:

```c
strncpy(c->name, name, sizeof c->name - 1);
c->name[sizeof c->name - 1] = '\0';
```

Copy at most 11 characters and always write the terminator at index 11. For short names
`strncpy` has already zero-filled the rest; for long names the explicit assignment terminates
the truncated copy. This is exactly the documented contract ("names longer than
`DL_NAME_MAX - 1` characters are truncated to `DL_NAME_MAX - 1` characters").

After the fix:

```console
$ make run
t_ms,door_switch[bool],chamber_tem[degC],chamber_rh[%RH],heater_duty[%]
$ make test
65 checks, 0 failed
RESULT: PASS
```

Note what the fix reveals: `chamber_temp` does not fit into the field and is now stored as
`chamber_tem`. That is correct behaviour for this code, and a decision for the people who own
the configuration: pick a name of at most 11 characters, or enlarge `DL_NAME_MAX` in a
coordinated change of the shared header. A fix is not finished until this is written into the
hand-over note - silently truncated column names are their own small bug report waiting to
happen.

### Alternative fixes

* `snprintf(c->name, sizeof c->name, "%s", name);` - always terminates, truncates the same way.
  Heavier than needed on a small controller, and gcc may warn with `-Wformat-truncation` when
  it can prove truncation.
* A hand-written loop like the one already used for `unit` - explicit, no library semantics to
  remember. Using one helper for both members would have prevented the inconsistency.
* `strlcpy()` - does exactly this, but it is not in ISO C; it exists on macOS/BSD and only in
  recent glibc, so it fails the portability rule of this repository.
* Rejecting long names with `DL_ERR_ARG` is a defensible design, but it is not what the header
  promises, and the tests hold the code to the documented contract.
* Not a fix: zero-filling the struct first (`dl_init` already does) or enlarging the buffer.
  Both only move the length at which the terminator goes missing.

## 4. Prevention

* **Coding rule.** No bare `strncpy` into something that will be used as a string. Either wrap
  it once (`copy_cstr(dst, cap, src)` that always terminates and returns whether it truncated)
  or do not use it. If a field really is fixed-width and unterminated, mark it
  (`__attribute__((nonstring))` on gcc) and never pass it to `%s`/`strlen`.
* **Review question.** For every string copy: "what are the stored bytes when the source has
  exactly `size - 1`, `size` and `size + 1` characters?" Three cases, written out.
* **Test.** Boundary-length tests for every text field - that is what
  `test_name_lengths` does (10, 11, 12 and 19 characters) and it would have failed on day one.
  A test with only "reasonable" names proves nothing about a buffer.
* **Tools, honestly.** On this file gcc 13.3 (`-Wall -Wextra`, `-O0` to `-O3`, with
  `-Wstringop-truncation` enabled by `-Wall`) reports nothing, and neither does clang 18.
  clang-tidy 18's `bugprone-not-null-terminated-result` is silent too; its generic
  `clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling` check lists the
  `strncpy` line (together with every `memset`), which is a pointer to the line but not a
  diagnosis. cppcheck 2.13 `--enable=all` reports nothing relevant. ASan and Valgrind cannot see
  an overrun inside one object. The boundary test is the check that works.
* **Design.** Keep text members last in a struct, or keep a length next to them. It does not
  fix anything, but an unterminated name followed by another `char` array produces a visibly
  glued string instead of bytes that only break a parser two weeks later.

## References

* ISO/IEC 9899:2011 (C11) 7.24.2.4 "The strncpy function"; 6.5.6 (pointer arithmetic past the
  end of an array object).
* `man 3 strncpy` - https://man7.org/linux/man-pages/man3/strncpy.3.html
* GCC manual, "Warning Options", `-Wstringop-truncation` and the `nonstring` attribute -
  https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
* Textbook chapters `tb-1-02-pointers-arrays-strings`, `tb-1-05-structs-unions-layout-endianness`.
