# Solution: the dosing pump that goes wrong after a service visit

## Investigation

`make run` shows the damage appearing during the report: the header prints a delivered volume of
53898301.2 ml, and every dose afterwards is absurd. The dose code reads `s_status`, so watch it.
`make gdb-server`, then `gdb-multiarch build/app.elf` (GDB 15, QEMU 8.2):

```text
Breakpoint 1, report_send (time_s=time_s@entry=2580) at src/report.c:119
$1 = {steps_per_ml = 1600, total_x10 = 285, doses = 42, peak_pressure = 76}   (p s_status)
$2 = (pump_status_t *) 0x20001c08 <s_status>
$3 = (uint32_t *) 0x20001c18                                                  (p &_ebss)
$4 = 1000                                  (p/d (char*)&_estack - (char*)&_ebss)

(gdb) watch s_status.total_x10
(gdb) continue
Old value = 285
New value = 356
0x08000486 in add_char (t=t@entry=0x20001bac <s_trace+932>, c=100 'd') at src/report.c:19
#0  add_char (...) at src/report.c:19
#1  add_str (..., s=... " steps/ml\ndelivered:   ") at src/report.c:24
#2  add_header (time_s=2580, t=0x20001bac <s_trace+932>) at src/report.c:86
#3  report_send (time_s=time_s@entry=2580) at src/report.c:123
#4  main () at src/main.c:37
$5 = (void *) 0x20001b94 <s_trace+908>                                        (p $sp)
0x20001c08 <s_status>:	"vered\001"                                          (x/s &s_status)
```

The pump's state contains the letters of "delivered". The writer is legitimate code; its
destination is wrong. `$sp` is 0x20001b94, which is *below* `_ebss` (0x20001c18): the stack is
132 bytes inside `.bss`, and the `struct text` itself lives inside `s_trace`.

The budget, from the map file and `-fstack-usage`:

```text
.bss            0x20000000     0x1c18           (7192 bytes)
 .bss.s_next_sequence   0x20000000        0x4
 .bss.s_ring            0x20000004     0x1800
 .bss.s_trace_next      0x20001804        0x4
 .bss.s_trace           0x20001808      0x400
 (then .bss.s_status, 16 bytes, at 0x20001c08)
                0x00000200                        _min_stack_size = 0x200

src/report.c:118:6:report_send	1072	static
```

1000 bytes of stack exist, `report_send` alone needs 1072.

## Root cause

A Cortex-M has no stack limit register and, without an MPU region set up for it, no guard: a push
is an ordinary store to `SP - 4`, and the address below the stack is simply the last variable in
`.bss`. The linker script's `_min_stack_size` only makes the link fail if `.data + .bss` leave
less than that number; it is a statement by a human (512 bytes) that nobody compared with what
the code does. Version 1.4 spent most of the remaining RAM on the event history and added a
function with a 1 KiB local buffer. Either change alone would have been harmless.

The buffer is filled from its lowest address upwards, so the part of the frame that lies in
`.bss` is exactly the part that gets written, over `s_status`, which the linker happened to place
last.

## The fix

`solution/src/report.c` formats into a 96-byte piece, updates the CRC, sends and reuses it. The
output is byte for byte the same and `report_send`'s frame drops to 136 bytes.
`solution/linker.ld` raises `_min_stack_size` to 0x300, so that a future `.bss` growth that would
recreate the condition fails at link time.

## Alternative fixes

* A `static` 1 KiB buffer: moves the bytes from stack to `.bss`, and there are only about 1000
  bytes left, so it does not link with an honest `_min_stack_size`. It works only together with a
  smaller trace or ring.
* Shrinking the pressure trace would pay for a buffer, at the cost of a feature.
* Putting the stack at the *bottom* of RAM (below `.data`) turns an overflow into a bus fault at
  the first bad push instead of silent corruption. A good second line of defence, not a fix.
* An MPU guard region, or `PSPLIM`/`MSPLIM` on Armv8-M parts, does the same in hardware.

## Prevention

* Derive `_min_stack_size` from measurement (`-fstack-usage` plus the call graph, or painting the
  stack and reading the high-water mark), and write down the source of the number next to it.
* Compile firmware with `-Wstack-usage=256` (chosen per project) so a 1 KiB local is a build
  warning.
* Review question for every buffer: "stack or static, and which budget pays?"
* Paint the free RAM at boot and report the untouched remainder as telemetry.
