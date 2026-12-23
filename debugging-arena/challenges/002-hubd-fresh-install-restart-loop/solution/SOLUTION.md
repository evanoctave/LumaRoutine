# Solution - The daemon that never comes up on a fresh install

Tool output below was captured on Linux x86-64 with gcc 13.3, gdb 15.1 and the Makefile's
default flags (`-O0 -g`). Addresses differ per machine; the structure of the output does not.

## 1. Reproduce

```console
$ make run
build/hubd --check conf/minimal.conf
hubd: loading conf/minimal.conf
make: *** [Makefile:42: run] Segmentation fault
```

Deterministic. `make run-ok` (the lab3 file) works. So the difference is in the input, and
the short file is the one that fails - which already suggests "something that is *absent*
from the file", i.e. a default.

## 2. Investigation

### Where

```console
$ gdb -q --args build/hubd --check conf/minimal.conf
(gdb) run
hubd: loading conf/minimal.conf

Program received signal SIGSEGV, Segmentation fault.
0x00005555555554fb in endpoint_split (spec=0x555555557018 "localhost:1883", host=0x7fffffffb4b8, port=0x7fffffffb4c0, default_port=1883) at src/endpoint.c:28
28	        *colon = '\0';
(gdb) bt
#0  0x00005555555554fb in endpoint_split (spec=0x555555557018 "localhost:1883", host=0x7fffffffb4b8, port=0x7fffffffb4c0, default_port=1883) at src/endpoint.c:28
#1  0x0000555555555f1a in finalize (cfg=0x7fffffffb490, err=0x7fffffffb4d0 "\f", errlen=160) at src/config.c:229
#2  0x00005555555560fd in config_load_stream (cfg=0x7fffffffb490, in=0x55555555b2b0, err=0x7fffffffb4d0 "\f", errlen=160) at src/config.c:261
#3  0x00005555555561db in config_load_file (cfg=0x7fffffffb490, path=0x7fffffffbf1c "conf/minimal.conf", err=0x7fffffffb4d0 "\f", errlen=160) at src/config.c:278
#4  0x00005555555563ca in main (argc=3, argv=0x7fffffffb6a8) at src/main.c:26
```

### The pointer is fine

```console
(gdb) print colon
$1 = 0x555555557021 ":1883"
(gdb) print *colon
$2 = 58 ':'
(gdb) x/i $pc
=> 0x5555555554fb <endpoint_split+210>:	movb   $0x0,(%rax)
(gdb) print $_siginfo._sifields._sigfault.si_addr
$3 = (void *) 0x555555557021
(gdb) print $_siginfo.si_code
$4 = 2
```

This is not a NULL pointer and not garbage. `colon` points at the `:` of
`"localhost:1883"`, the debugger reads the byte without complaint, and the faulting
instruction is a one-byte *store* (`movb $0x0,(%rax)`) to exactly that address. `si_code` 2
is `SEGV_ACCERR`: "the address is mapped, but the mapping does not allow this access".
(Challenge 001 dies with `si_code` 1, `SEGV_MAPERR`: nothing mapped there at all.)

### What kind of memory is it

```console
(gdb) info proc mappings
          Start Addr           End Addr       Size     Offset  Perms  objfile
      0x555555554000     0x555555555000     0x1000        0x0  r--p   .../build/hubd
      0x555555555000     0x555555557000     0x2000     0x1000  r-xp   .../build/hubd
      0x555555557000     0x555555558000     0x1000     0x3000  r--p   .../build/hubd
      0x555555558000     0x555555559000     0x1000     0x3000  r--p   .../build/hubd
      0x555555559000     0x55555555a000     0x1000     0x4000  rw-p   .../build/hubd
      0x55555555a000     0x55555557b000    0x21000        0x0  rw-p   [heap]
      ...
      0x7ffffffdb000     0x7ffffffff000    0x24000        0x0  rw-p   [stack]
```

(paths shortened). `0x555555557021` lies in the third line: file offset `0x3000` of the
executable itself, permissions `r--p` - readable, **not writable**. The section table says
what the linker put there:

```console
$ readelf -SW build/hubd | grep -E "Name|\.rodata|\.data |\.text"
  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al
  [16] .text             PROGBITS        0000000000001340 001340 00110c 00  AX  0   0 16
  [18] .rodata           PROGBITS        0000000000003000 003000 000356 00   A  0   0  8
  [26] .data             PROGBITS        0000000000005000 004000 000010 00  WA  0   0  8
```

Offset `0x3000` is `.rodata`, flags `A` (allocated) without `W`. The string is a constant
baked into the program image.

### How it got there

```console
(gdb) up
#1  0x0000555555555f1a in finalize (cfg=0x7fffffffb490, ...) at src/config.c:229
229	    if (endpoint_split(cfg->upstream, &cfg->upstream_host, &cfg->upstream_port,
(gdb) print *cfg
$5 = {site = 0x55555555c4a0 "greenhouse-2", topic_prefix = 0x555555557010 "sensors", upstream = 0x555555557018 "localhost:1883", spool_dir = 0x555555557027 "/var/spool/hubd", interval_s = 60, log_level = LOG_INFO, upstream_host = 0x0, upstream_port = 0, owned = 1}
```

Four string members, two kinds of address. `site` (`0x55555555c4a0`) is in the `[heap]`
range: it came from the file and was copied by `set_string()`. The other three
(`0x5555555570xx`) are in `.rodata`: nobody set them, so they still point at the literals
assigned in `config_init()`. `owned = 1` says the same thing: only bit 0 (`OWN_SITE`) is set.

### AddressSanitizer agrees

```console
$ make SAN=1 run
build-san/hubd --check conf/minimal.conf
hubd: loading conf/minimal.conf
AddressSanitizer:DEADLYSIGNAL
=================================================================
==26002==ERROR: AddressSanitizer: SEGV on unknown address 0x557bf773e229 (pc 0x557bf7739a26 bp 0x7ffec2459120 sp 0x7ffec2459050 T0)
==26002==The signal is caused by a WRITE memory access.
    #0 0x557bf7739a26 in endpoint_split src/endpoint.c:28
    #1 0x557bf773c218 in finalize src/config.c:229
    #2 0x557bf773c56f in config_load_stream src/config.c:261
    #3 0x557bf773c72d in config_load_file src/config.c:278
    #4 0x557bf773cfec in main src/main.c:26
```

"Caused by a WRITE memory access" to an address that is neither NULL nor near it. ASan has
no shadow-memory verdict here ("can not provide additional info") because the address is not
heap, stack or a global it instruments - it only relays the signal. The READ/WRITE line is
the useful part.

## 3. Root cause

Two pieces of code are each reasonable alone and wrong together.

`endpoint_split()` splits `host:port` *in place*: it overwrites the `:` with a NUL so that
the caller's buffer becomes the host string. Its header says so explicitly ("Writable ...
Modified as described"). That is a normal, allocation-free C idiom.

`config_init()` sets defaults by pointing the `char *` members at string literals:

```c
cfg->upstream = "localhost:1883";
```

and `finalize()` passes `cfg->upstream` to `endpoint_split()` whether it is a heap copy from
the file or still the literal.

The language rule (C11 6.4.5 paragraph 7): a string literal creates an array with static
storage duration, and "if the program attempts to modify such an array, the behavior is
undefined". For historical reasons the array's type in C is `char[N]`, **not**
`const char[N]`, so assigning it to a `char *` compiles without a diagnostic under
`-Wall -Wextra -Wpedantic`. The toolchain is free to place literals in a read-only section
(`.rodata`), the loader maps that section without write permission, and the store traps.

Why it took a year: the old installer wrote every key into `hubd.conf`, so `upstream` was
always replaced by a heap copy before `finalize()` ran. The first configuration file ever to
omit `upstream` was the quick-start file shipped with 2.3. The other literal defaults
(`site`, `topic_prefix`, `spool_dir`) are only ever read, so they never hurt.

A `host` without a port would not have crashed either (`colon == NULL`, nothing written):
the bug needs a default that contains a `:`.

On a microcontroller the same store has a different symptom: literals live in flash, a plain
store to a flash address cannot change it, and depending on the part the store is ignored
or raises a fault (not checked on hardware for this write-up). Either way the "split" does
not happen.

## 4. The fix

`solution/src/config.c`, in `finalize()`:

```c
/* endpoint_split() writes into the string it is given. The value from the file is a
 * private heap copy, but the built-in default is a string literal: copy it first. */
if ((cfg->owned & OWN_UPSTREAM) == 0u &&
    set_string(cfg, &cfg->upstream, OWN_UPSTREAM, cfg->upstream) != 0) {
    set_error(err, errlen, "out of memory");
    return -1;
}
if (endpoint_split(cfg->upstream, ...
```

Why this is correct: after it, `cfg->upstream` is always memory the configuration owns and
may modify, which is exactly the precondition in `endpoint.h`. The copy is recorded in
`owned`, so `config_free()` releases it, and every load starts again from the untouched
literal - which is what the reload test checks. `set_string()` duplicates its argument
before it replaces the member, so passing the member itself as the value is safe.

```console
$ make run          # with the fix
build/hubd --check conf/minimal.conf
hubd: loading conf/minimal.conf
site         = greenhouse-2
topic_prefix = sensors
upstream     = localhost:1883
spool_dir    = /var/spool/hubd
interval_s   = 60
log_level    = info
hubd: configuration OK
$ make test
8 case(s) run, 0 failed
ALL TESTS PASSED
```

Also run: `make SAN=1 test` and `make CC=clang test` with the fix - both pass.

## 5. Alternatives

- **Copy every default in `config_init()`** (all strings always owned, no `owned` bitmask).
  Cleaner invariant - "every string in a `config_t` is heap memory" - at the price of four
  small allocations and of `config_init()` being able to fail, which its `void` signature in
  the read-only header does not allow. In a code base you control, this is the better design.
- **Make `endpoint_split()` non-destructive** (return the host length, or copy into a caller
  buffer). Removes the hazard for every caller, but changes a documented interface that the
  tests call directly with their own buffers; it is a redesign, not a bug fix.
- **Change the default to `"localhost"`** and let the default port apply. `strrchr()` then
  finds no colon and nothing is written. It passes the tests and leaves a trap: the next
  person who adds a port to the default, or adds a second in-place operation, gets the same
  crash. Fixes that work by coincidence need at least a comment.
- **Turn the default into a writable static array** (`static char def[] = "localhost:1883"`).
  No crash on the first load - and the split permanently changes the shared default to
  `"localhost"`. Every later load in the same process (SIGHUP reload) then only works
  because the fallback port happens to be the same 1883; with any other default port it
  would be silently lost after the first load, and the tests here would not notice. Do not
  trade a crash for shared mutable state.

## 6. Prevention

- **Compiler flag.** `-Wwrite-strings` makes string literals `const char[]` for the purpose
  of diagnostics. Actually run on the broken file:

  ```console
  $ gcc -std=c11 -Wall -Wextra -Wpedantic -Wwrite-strings -Iinclude -c src/config.c
  src/config.c: In function 'config_init':
  src/config.c:64:24: warning: assignment discards 'const' qualifier from pointer target type [-Wdiscarded-qualifiers]
     64 |     cfg->site          = "unnamed";
  ...
  src/config.c:66:24: warning: assignment discards 'const' qualifier from pointer target type [-Wdiscarded-qualifiers]
     66 |     cfg->upstream      = "localhost:1883";
  ```

  Four warnings in gcc, one per literal default (clang 18 with the same flag also warns on
  these lines). `-Wwrite-strings` is not part of `-Wall` or `-Wextra` in C; add it to every
  new project on day one. (In C++ the conversion is simply ill-formed.)
- **Coding rule.** A pointer that may refer to a string literal is declared `const char *`.
  If a structure member has to be `char *` because the structure owns and frees the string,
  then it never points at a literal - defaults are copied.
- **Review question.** For every function that modifies a string argument in place
  (`strtok`, a hand-written split or trim, `*p = '\0'`): "can any caller hand this a literal
  or someone else's buffer?"
- **Test.** The loader had tests with complete files only. A configuration loader needs the
  empty-file test: it is the one input that exercises every default at once.
- **Process.** "No code change" was true and irrelevant. A packaging change that alters the
  input the program sees is a change to the program's behaviour and gets the same smoke test:
  start the service once with the file that ships.
