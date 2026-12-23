# Solution - The loader that dies on the rework bench

Output below was captured on Linux x86-64 with gcc 13 and gdb at the Makefile's `-O2 -g`.
Addresses differ between machines; the value in frame 0 does not.

## 1. Core dump

```console
$ ulimit -c unlimited
$ build/fwagent data/rework-2026-12-16.hex
Segmentation fault      (core dumped)
$ gdb build/fwagent core
Program terminated with signal SIGSEGV, Segmentation fault.
#0  0x0000000008000241 in ?? ()
(gdb) bt
#0  0x0000000008000241 in ?? ()
#1  0x00005610de3beaf8 in loader_dispatch (l=l@entry=0x5610de3c1060 <loader>, cmd=<optimized out>, payload=..., len=<optimized out>, reply=...) at src/loader.c:149
#2  0x00005610de3be329 in main (...) at src/main.c:47
(gdb) frame 1
149	        reply->status = l->handlers[index](l, payload, len, reply);
```

The line is an indirect call through a table. The program counter is whatever the table slot
contained. `index` and `cmd` are optimised out.

## 2. Is the table damaged?

```console
(gdb) print/x l->handlers
$3 = {0x5610de3be680, 0x5610de3be940, 0x5610de3be6c0, 0x5610de3be780, 0x5610de3be8c0, 0x5610de3be6a0}
```

All six entries are plausible code addresses. The table is intact, so the CPU did not use one
of these six: the index was outside the table.

## 3. Where 0x08000241 came from

The last request is `A5 01 00 01`: command `0x01`. Protocol 2 commands start at `0x10`, so
`index = 0x01 - 0x10 = -15`. Read the slot the code actually used:

```console
(gdb) print &l->handlers[0]
$4 = (loader_handler_t *) 0x5610de3c2170 <loader+4368>
(gdb) print &l->page_buf
$5 = (uint8_t (*)[256]) 0x5610de3c2070 <loader+4112>
(gdb) x/2wx (char*)&l->handlers[0] + (0x01-0x10)*8
0x5610de3c20f8:	0x08000241	0x00000000
(gdb) print (char*)&l->handlers[0] + (0x01-0x10)*8 - (char*)l->page_buf
$6 = 136
```

The "function pointer" is bytes 136..143 of the page buffer: part of the firmware image that
station 1 downloaded. `08000241` is a Thumb code address from the image's vector table. The
loader jumped to an address that is meaningful for the target firmware and nonsense here.

The old tool (1.8) speaks protocol 1, where INFO was `0x01`. It works as the first request
after power-on only in the sense that the slot is then zero (a NULL call, crash at address 0);
after a download the destination is chosen by the downloaded data.

## 4. Why the sanitizers were silent

`make SAN=1 run` reports only the wild jump itself:

```text
==20091==ERROR: AddressSanitizer: SEGV on unknown address 0x000008000241 (pc 0x000008000241 ...)
```

The bad read stays inside the `loader_t` object, so ASan's redzones (which surround objects,
not members) are not touched. UBSan's array-bounds check did not fire either: GCC does not
instrument an array that is the last member of a structure, because C code traditionally uses
that shape for variable-length tails. `-fstrict-flex-arrays=3` (GCC 13, clang 16) removes that
leniency.

## 5. Root cause

`cmd` is a `uint8_t`, but `cmd - LOADER_CMD_BASE` is computed in `int` (integer promotion), so
codes below the base give a negative index. Only the upper bound is tested. Indexing before an
array is undefined behavior (C11 6.5.6p8). The check was complete when command codes started
at 0; renumbering them added a lower bound that nobody wrote.

## 6. Fix

`solution/src/loader.c` computes the index as `unsigned`, so codes below the base wrap to very
large values and the single comparison rejects them. Testing `index < 0 ||` as well is equally
correct and arguably clearer.

Not sufficient: checking the slot for NULL (after a download it is not NULL), or special-casing
`0x01` (the sweep in the tests tries every code).

## Prevention

- Coding rule: range-check an externally supplied selector on both sides, or compute it in an
  unsigned type and check once. Check it where it arrives.
- Review question after any renumbering: "Which checks assumed the old base?"
- Test: drive the dispatcher with all 256 codes. It is cheap and exhaustive.
- Build: `-fstrict-flex-arrays=3 -fsanitize=bounds` in the test build.
- Design: keep function-pointer tables `static const`, so they sit in read-only memory and
  cannot share an object with data that an attacker or a download controls. With writable data
  beside the table, this bug lets the sender choose where the processor jumps.
