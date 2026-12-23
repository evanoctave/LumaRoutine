# Solution - The release tool that asks for a file nobody built

**Root cause in one sentence:** `path_join()` asks the arena for `total` bytes, where `total` is
the number of *characters* of `"<dir>/<rel>"`, and then writes `total + 1` bytes (the characters
plus the terminating `'\0'`); the terminator therefore lands one byte past the block, and when
`total` is a multiple of the arena's 8-byte block granularity that byte is the first byte of the
next allocation, which overwrites it.

All output below was captured on Linux x86-64 with gcc 13.3 and gdb 15.1.

## 1. Investigation

### Turn "it depends on the name" into a rule

| output dir | manifest file | characters in `<dir>/<file>` | result |
|---|---|---|---|
| `out` | `boot/bl2.bin` | 3 + 1 + 12 = **16** | wrong (`...binapp`) |
| `out` | `app/ctrl200.bin` | 3 + 1 + 15 = 19 | ok |
| `out` | `fpga/top_rev_c2.bit` | 3 + 1 + 19 = 23 | ok |
| `out` | `cfg/factory_defaults.bin` | 3 + 1 + 24 = 28 | ok |
| `dist` | `boot/bl2.bin` | 4 + 1 + 12 = 17 | ok |
| `dist` | `fpga/top_rev_c2.bit` | 4 + 1 + 19 = **24** | wrong (`...bitparams`) |
| `out` | `boot/bl.bin` (old name) | 3 + 1 + 11 = 15 | ok |
| `out` | `boot/bl_2.bin` (workaround) | 3 + 1 + 13 = 17 | ok |

A path is wrong exactly when its length is a multiple of 8, and what is appended is always the
*name of the next manifest entry* (`app` follows `bootloader`, `params` follows `fpga`). The
test output agrees: "dir length 1, file length 6" is 1 + 1 + 6 = 8, and 42 of 336 combinations
is one in eight.

Prediction for the directory `/`: no separator is added, so the lengths are 13, 16, 20 and 25 -
the `app` line must be wrong and must end in `fpga`:

```console
$ build/relman data/release.manifest /
bootloader   0x08000000  /boot/bl2.bin
app          0x08008000  /app/ctrl200.binfpga
fpga         -           /fpga/top_rev_c2.bit
params       0x080E0000  /cfg/factory_defaults.bin
```

A rule with the number 8 in it points at the arena: `include/arena.h` says every block occupies
a multiple of `ARENA_ALIGN` = 8 bytes.

### Was the terminator never written, or destroyed later?

gdb command file (the address of the watched byte is the returned pointer plus the string
length, 16):

```text
break path_join
run data/release.manifest out
finish
set $p = (char *)$
x/s $p
print (unsigned long)strlen($p)
print strings->used
x/24cb $p
watch -l *(char *)($p + 16)
continue
bt 4
```

```console
$ gdb -q -batch -x session.gdb build/relman
Breakpoint 1, path_join (a=0x7fffffffb3e0, dir=0x7fffffffbf34 "out", rel=0x55555555a0cc <text+140> "boot/bl2.bin", ' ' <repeats 13 times>, "@ 0x08000000\napp        = app/ctrl200.bin"..., rel_len=12) at src/path.c:7
7	    size_t dir_len = strlen(dir);
0x000055555555603b in parse_line (m=0x7fffffffb400, strings=0x7fffffffb3e0, line=..., base_dir=0x7fffffffbf34 "out") at src/manifest.c:143
143	    e->path = path_join(strings, base_dir, file.ptr, file.len);
Value returned is $1 = 0x555555559050 <g_string_store+16> "out/boot/bl2.bin"
0x555555559050 <g_string_store+16>:	"out/boot/bl2.bin"
$2 = 16
$3 = 32
0x555555559050 <g_string_store+16>:	111 'o'	117 'u'	116 't'	47 '/'	98 'b'	111 'o'	111 'o'	116 't'
0x555555559058 <g_string_store+24>:	47 '/'	98 'b'	108 'l'	50 '2'	46 '.'	98 'b'	105 'i'	110 'n'
0x555555559060 <g_string_store+32>:	0 '\000'	0 '\000'	0 '\000'	0 '\000'	0 '\000'	0 '\000'	0 '\000'	0 '\000'
Hardware watchpoint 2: -location *(char *)($p + 16)

Hardware watchpoint 2: -location *(char *)($p + 16)

Old value = 0 '\000'
New value = 97 'a'
__memcpy_avx512_unaligned_erms () at ../sysdeps/x86_64/multiarch/memmove-vec-unaligned-erms.S:325
#0  __memcpy_avx512_unaligned_erms () at ../sysdeps/x86_64/multiarch/memmove-vec-unaligned-erms.S:325
#1  0x00005555555557d1 in arena_strndup (a=0x7fffffffb3e0, s=0x55555555a0f2 <text+178> "app        = app/ctrl200.bin"..., len=3) at src/arena.c:37
#2  0x0000555555556003 in parse_line (m=0x7fffffffb400, strings=0x7fffffffb3e0, line=..., base_dir=0x7fffffffbf34 "out") at src/manifest.c:139
#3  0x000055555555614b in manifest_parse (...) at src/manifest.c:167
```

(Long string arguments are shortened with `...` here; nothing else is edited.)

Read it in order:

* Right after `path_join` returns, the string is correct: `"out/boot/bl2.bin"`, 16 characters.
* It starts at `g_string_store+16` and the arena says `used == 32`. The block that belongs to
  this path is therefore bytes 16..31 - exactly the 16 characters. **The terminator is at
  `g_string_store+32`, which is the first byte the arena has *not* handed out.**
* The watchpoint fires when `arena_strndup()` copies the next entry's name, `"app"`, into its
  own block, which legitimately starts at `+32`. `'\0'` becomes `'a'`. Nothing in that
  backtrace is wrong.

So the code that is wrong is the code that wrote a byte it did not own: `path_join`.

### Why the checkers are silent

```console
$ valgrind -q --error-exitcode=9 build/relman data/release.manifest out; echo "valgrind rc=$?"
bootloader   0x08000000  out/boot/bl2.binapp
...
valgrind rc=0
$ make SAN=1 run        # no report either, same wrong path
```

Valgrind tracks blocks returned by `malloc`; ASan places poisoned red zones around heap blocks,
stack variables and globals. `relman` carves all of its strings out of **one** global array,
`g_string_store`. A write one byte past an arena block is still a write inside that array, so
for both tools it is a perfectly valid access. A custom allocator hides its internal overflows
from memory checkers unless it is taught to cooperate (see Prevention).

## 2. Root cause

`src/path.c`:

```c
size_t total = dir_len + (need_sep ? 1u : 0u) + rel_len;   /* <dir> '/' <rel> */

char *out = arena_alloc(a, total);      /* room for the characters ... */
...
memcpy(p, rel, rel_len);
p += rel_len;
*p = '\0';                               /* ... and one more byte written */
```

The comment is accurate about what was counted: the directory, the slash, the file. The `+ 1`
that every C string needs for its terminator was "used up" mentally by the slash. This is the
classic off-by-one of string code: **a string of N characters occupies N + 1 bytes**
(`strlen` does not count the terminator; C11 7.1.1 defines a string as the characters *and* the
terminating null character).

Why it survived two years: `arena_alloc()` rounds every request up to a multiple of 8.

* `total = 19` occupies 24 bytes. The terminator goes to byte 19 of the block: inside the
  padding, owned by nobody else. Harmless by luck.
* `total = 16` occupies 16 bytes. The terminator goes to byte 16: the first byte of whatever is
  allocated next. `parse_line()` allocates the next entry's name there, the terminator is
  replaced by its first letter, and `printf("%s")` runs through both strings until it meets the
  terminator of the name.

Seven out of eight lengths hide the bug, and the eighth turns it into "the path depends on the
file name". Renaming `bl2.bin` to `bl_2.bin` changed the length from 16 to 17 and moved the
terminator back into padding - a workaround that fixes nothing and breaks again with the next
rename (or the next output directory, as the `dist` experiment showed).

Two further consequences the tests check:

* If the affected path is the last allocation and the arena is exactly full, the terminator is
  written **outside the arena buffer** - a real out-of-bounds write into whatever the linker put
  behind `g_string_store` (`test_join_exact_fit` catches it with guard bytes).
* In the same situation the function reports success for a string that does not fit; the
  header promises `NULL`.

## 3. The fix

`solution/src/path.c`:

```c
/* total counts characters; a C string of total characters occupies total + 1 bytes */
char *out = arena_alloc(a, total + 1u);
```

The block now owns the terminator. The header's statement "the result occupies exactly
`strlen(result) + 1` bytes of the arena before rounding" holds, an exactly fitting arena works,
and a one-byte-too-small arena makes `path_join` return `NULL` without touching anything.

```console
$ make run
build/relman data/release.manifest out
bootloader   0x08000000  out/boot/bl2.bin
...
build/relman data/release.manifest dist
...
fpga         -           dist/fpga/top_rev_c2.bit
$ make test
357 checks, 0 failed
RESULT: PASS
```

Remove the `bl_2.bin` workaround from the bootloader build in the same change, and say so in
the ticket; otherwise it stays forever with nobody remembering why.

### Alternative fixes

* Build the string with the existing, correct primitive: reserve with
  `arena_strndup`-style `len + 1` logic in one helper (`arena_alloc_str(a, len)`) and let
  `path_join` use it. One place that knows about the terminator is better than two.
* `snprintf(out, total + 1, "%.*s/%.*s", ...)` after allocating `total + 1`: same size
  computation, less pointer arithmetic.
* Not a fix: making `arena_alloc` add a spare byte or zero its padding. The exact-fit and
  accounting tests reject it, and it would hide the next off-by-one as well.
* Not a fix: clearing the arena at start-up. The terminator is not missing because of old
  contents; it is overwritten by the next block's contents.

## 4. Prevention

* **Coding rule.** Never compute a string buffer size inline. Write
  `size_t len = ...; alloc(len + 1)` with the `+ 1` on the allocation line, or use one helper
  that takes a length and adds the terminator itself. A `+ 1` in a size expression should be
  nameable: "this one is the slash, this one is the NUL".
* **Review question.** "For each write into this buffer: what is the highest index written, and
  what is the size requested?" Do it with concrete numbers (`"out"`, `"boot/bl2.bin"`).
* **Test.** Allocator-level tests must not rely on slack: fill the arena memory with a
  non-zero pattern, allocate something *after* the object under test, and test the exact-fit
  and one-byte-short cases with guard bytes behind the buffer. All three are in
  `tests/test_relman.c`; a test that only joins one path and compares it immediately passes on
  the broken code.
* **Make the checker see the arena.** AddressSanitizer has an interface for custom allocators:
  `ASAN_POISON_MEMORY_REGION(addr, size)` / `ASAN_UNPOISON_MEMORY_REGION` from
  `<sanitizer/asan_interface.h>`. Poison the whole buffer in `arena_init` and unpoison exactly
  the *requested* `n` bytes in `arena_alloc` (not the rounded size). Tried in a scratch copy of
  the broken tree (two added lines in `src/arena.c`), `make SAN=1 all` and then:

  ```console
  $ build/relman data/release.manifest out
  ==24598==ERROR: AddressSanitizer: use-after-poison on address 0x5610a4c2e220 at pc 0x5610a4c21e72 bp 0x7fffb0c45e10 sp 0x7fffb0c45e00
  WRITE of size 1 at 0x5610a4c2e220 thread T0
      #0 0x5610a4c21e71 in path_join src/path.c:35
      #1 0x5610a4c23deb in parse_line src/manifest.c:143
      #2 0x5610a4c24408 in manifest_parse src/manifest.c:167
      #3 0x5610a4c20bb3 in main src/main.c:57
  ...
  0x5610a4c2e220 is located 32 bytes inside of global variable 'g_string_store' defined in 'src/main.c:20:3' (0x5610a4c2e200) of size 4096
  ```

  The tool names the faulty line on the first run, for every path length, not only for
  multiples of 8. Valgrind has the equivalent client requests (`VALGRIND_MAKE_MEM_NOACCESS` and
  friends in `memcheck.h`; not tried here). The challenge tree deliberately does not contain
  this; it is the single most valuable change to make to any arena you write.
* **Compiler.** Nothing to expect: gcc 13.3 and clang 18.1 at `-O0` to `-O3` with
  `-Wall -Wextra -Wpedantic` are silent, because the block size is a run-time value.

## References

* ISO/IEC 9899:2011 (C11) 7.1.1 "Definitions of terms" (string, length of a string);
  7.24.6.3 "The strlen function".
* Clang documentation, "AddressSanitizer" (manual poisoning) -
  https://clang.llvm.org/docs/AddressSanitizer.html
* Valgrind user manual, Memcheck client requests - https://valgrind.org/docs/manual/mc-manual.html
* GDB manual, "Setting Watchpoints" - https://sourceware.org/gdb/current/onlinedocs/gdb.html/Set-Watchpoints.html
* Textbook chapters `tb-1-02-pointers-arrays-strings`, `tb-1-04-dynamic-memory-management`.
