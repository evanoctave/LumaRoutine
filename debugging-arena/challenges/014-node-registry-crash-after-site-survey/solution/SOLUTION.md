# Solution: the registry that dies two nodes after the survey

## Investigation

**1. Look at the crash.**

```
$ gdb -q -batch -ex run -ex bt -ex 'print head' -ex 'x/8xb &head' --args build/noderegd data/survey.cap
Program received signal SIGSEGV, Segmentation fault.
0x0000555555555789 in pool_alloc (p=0x555555558060 <registry>) at src/pool.c:33
33	    p->free_head = head->next;
#1  announce (r=..., node_id=107, ...) at src/registry.c:94
$1 = (pool_link_t *) 0x74697320726f736e
0x7fffffffaa88:	0x6e	0x73	0x6f	0x72	0x20	0x73	0x69	0x74
```

The "pointer" is the text `nsor sit`. So free-list links were overwritten with characters from
some node's strings. The allocator is the victim.

A `make SAN=1` build reports the same thing one step earlier in words
(`src/pool.c:33:24: runtime error: member access within misaligned address 0x74697320726f736e`)
and then a SEGV in `pool_alloc`. It does not report the write: all the blocks are inside one
array, so AddressSanitizer sees nothing wrong with moving from one block to the next.

**2. Watch a link.** Stop at the fifth allocation and watch the link two blocks above the one
about to be handed out:

```
(gdb) print *p
$1 = {free_head = 0x5555555582a0 <storage+384>, block_size = 96, capacity = 16, in_use = 4}
(gdb) set $b = (char*)p->free_head
(gdb) watch *(void**)($b + 2*96)
(gdb) continue
Old value = (void *) 0x5555555583c0 <storage+672>
New value = (void *) 0x62206e55555583c0
(gdb) bt
#0  __memcpy_avx512_unaligned_erms ()
#1  put_string (dst=0x5555555582af <storage+399> "North wing, level 2, plant room B ...") at src/registry.c:76
#2  announce (r=..., node_id=105, ...) at src/registry.c:104
```

Node 105, the one with the long free-text location, wrote over at least two following blocks.
Nothing failed then. The crash came two allocations later.

**3. Why did the size check let it through?**

```
(gdb) print need            $1 = 8
(gdb) print a->name.len     $2 = 10
(gdb) print a->location.len $3 = 246
(gdb) print a->version.len  $4 = 5
```

10 + 246 + 5 + 3 = 264, and `need` is 8.

## Root cause

```c
uint8_t need = (uint8_t)(a->name.len + a->location.len + a->version.len + 3);
if (need > REG_TEXT_MAX) { return REG_ERR_TOO_LONG; }
```

The operands are promoted to `int`, so the sum is computed correctly, and then converted to
`uint8_t`, which keeps only the value modulo 256 (C11 6.3.1.3p2, well defined and silent). Each
length on the air fits one byte; their sum does not. The check compared the truncated value,
and the three `memcpy` calls used the full lengths.

The test failure shows a second input of the same kind: version 235 with a short name and
location.

## Fix

```c
size_t need = (size_t)a->name.len + a->location.len + a->version.len + 3u;
```

With `size_t` the largest possible value, 768, is represented exactly, so the comparison with
`REG_TEXT_MAX` means what it says.

Alternatives: check each length against the remaining room as it is added; or cut over-long
strings (that would change the contract in the header, which says to refuse).

Not a fix: a bigger `REG_TEXT_MAX`, or rejecting locations over some length while the sum is
still truncated.

## Prevention

- Coding rule: compute sizes and offsets in `size_t`. A wire-format width (`uint8_t`,
  `uint16_t`) belongs to the field, not to sums of fields.
- Review question: "what is the largest value this expression can take, and does the variable
  hold it?"
- Compiler: the explicit cast here silences every warning. Without the cast, gcc and clang
  only report the narrowing with `-Wconversion`; a cast added to quiet that warning needs a
  reason in review.
- Sanitizers: `-fsanitize=implicit-integer-truncation` (clang) reports implicit narrowing, not
  explicit casts.
- Tests: sweep each variable-length field over its whole wire range, not only up to the limit.
- Design: a pool can be given its own guard words, or ASan manual poisoning, so that
  block-to-block overflows are caught at the write.
