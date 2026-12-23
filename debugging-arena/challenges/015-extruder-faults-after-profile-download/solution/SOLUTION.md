# Solution: the extruder that faults after a successful download

## Investigation

**1. Where did it die?**

```
$ make gdb-server          # other terminal: gdb-multiarch build/extruder.elf
(gdb) target remote :3333
(gdb) break Default_Handler
(gdb) continue
Breakpoint 1, Default_Handler () at kit/startup.c:88
(gdb) bt
#0  Default_Handler () at kit/startup.c:88
#1  <signal handler called>
#2  0x092e092e in ?? ()
#3  0x080007ea in heater_tick () at src/heater.c:66
#4  0x0800068c in main () at src/main.c:70
(gdb) x/8wx $msp
0x2001ff98:  0x20000040  0x00000032  0x00000000  0x092e092e
0x2001ffa8:  0x00000001  0x080007eb  0x092e092e  0x00000000
```

`heater_tick` called through a pointer and landed at `0x092e092e`. The only indirect call there
is `s_heater.report`. `0x092e` is 2350: the hold temperature of the profile, 235.0 degC, twice.

**2. Who wrote it?**

```
(gdb) break main
(gdb) continue
(gdb) watch *(unsigned*)&s_heater.report
(gdb) continue          # heater_init stores the real pointer: 0 -> 0x080002ad
(gdb) continue
Old value = 134218413      (0x080002ad)
New value = 134220078      (0x0800092e)
params_write_block (offset=<optimized out>, count=8, ...) at src/params.c:26
(gdb) bt
#1  write_block (...) at src/protocol.c:38
#3  protocol_feed (...) at src/protocol.c:97
#4  main () at src/main.c:59
```

A profile write replaced the low half of the pointer; the next element replaces the high half.

**3. Why are they neighbours?** `build/extruder.map`:

```
.bss.s_profile  0x20000000   0x3c   params.o
.bss.s_heater   0x2000003c   0x14   heater.o
.bss.s_rx       0x20000050   0x25   protocol.o
```

`s_profile` is 30 x 2 = 0x3c bytes, so `s_profile[30]` and `s_profile[31]` are the four bytes
of `s_heater.report`.

**4. Which frame?** The session writes four blocks of 8 at offsets 0, 8, 16, 24. The last one
covers indices 24..31, and the profile ends at 29. The updated tool evidently pads its final
block.

## Root cause

Two layers each check one half of the condition:

- `protocol.c`: `count <= PROFILE_BLOCK_MAX` and the payload length matches `count`;
- `params.c`: `offset < PROFILE_POINTS`.

Neither checks `offset + count <= PROFILE_POINTS`, the only thing that makes
`s_profile[offset + i]` valid for every `i < count`. A length from a message was trusted.
Writing past the end of an array is undefined behaviour; on this target it silently modifies
whatever the linker placed next. The fault appears later, at the next status report, far from
the write.

## Fix

In the function that owns the array:

```c
if (count == 0u || count > PROFILE_POINTS || offset > PROFILE_POINTS - count) {
    return PARAM_ERR_RANGE;
}
```

The subtraction cannot wrap once `count <= PROFILE_POINTS` is known. `offset + count` would
also be safe here because both are promoted to `int`, but the subtraction form stays correct
when the types are `uint32_t` or `size_t`. Do not write `(uint16_t)(offset + count)`: offset
65535 wraps and is accepted (the test tries it).

With the fix, `make run` shows `host frame 5: NAK range` and the controller keeps running. The
last six points stay at their default of 60.0 degC, so the heater cools near the end of the
profile. That is the host tool's bug: report it, and have the tool send a short last block
(offset 24, count 6). Silently accepting the part that fits would contradict `params.h`.

## Prevention

- Coding rule: the module that owns a buffer checks the whole range itself; it does not rely on
  its callers.
- Review question: "which single condition proves every index used in this loop is in range?"
- Test: boundary writes (`offset = N - count`, `N - count + 1`, maximum offset).
- Host testing: `params.c` is portable; compiled for the PC with `-fsanitize=address`, the
  same frame reports a global-buffer-overflow at the write.
- Firmware hardening: keep function pointers `const` in flash where possible; check a `_Static`
  magic word or use the MPU to guard critical data.
