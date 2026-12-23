---
id: kb-openocd-and-debug-probes
title: "OpenOCD and debug probes"
type: note
domain: debugging
tags: [debugging, openocd, st-link, probe]
difficulty: 2
status: draft
prerequisites: [kb-swd-and-jtag]
next: [kb-remote-debugging-with-gdb]
verified: false
updated: 2026-12-23
aliases: [OpenOCD, ST-LINK, J-Link]
sources: [tb-4-19-stm32-development]
---

# OpenOCD and debug probes

A **debug probe** is the hardware that turns USB commands into SWD or JTAG signals (ST-LINK, J-Link, CMSIS-DAP devices). **OpenOCD** (Open On-Chip Debugger) is open-source host software that drives the probe and serves GDB. NUCLEO boards carry an ST-LINK on board, so one USB cable is enough.

```text
GDB :3333 --> OpenOCD --USB--> ST-LINK --SWD--> STM32
telnet :4444 --^
```

## Commands

```bash
openocd -f board/st_nucleo_f4.cfg                      # NUCLEO-F4 boards
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg  # probe + chip, other boards
openocd -f board/st_nucleo_f4.cfg \
        -c "program firmware.elf verify reset exit"     # flash and quit
```

| OpenOCD command (prefix with `monitor` in GDB) | Effect |
|---|---|
| `reset halt` | Reset and stop before any firmware runs |
| `halt`, `resume` | Stop, continue |
| `flash write_image erase firmware.elf` | Program flash |
| `mdw 0xE000ED28` | Read a memory word |
| `adapter speed 1000` | Set the interface clock in kHz |

For a `.bin` file you must add the load address (`program firmware.bin 0x08000000 verify reset exit` on STM32F4); ELF and Intel HEX files carry their own.

## When it will not connect

1. Cable carries data, not only charge; the probe enumerates on USB.
2. Board powered, target voltage reported is plausible.
3. No other program (IDE, second OpenOCD) holds the probe.
4. Linux: udev rules give your user access ([[udev-rules]]).
5. Firmware sleeps or remapped debug pins: connect under reset with `-c "reset_config srst_only srst_nogate connect_assert_srst"` (needs NRST wired to the probe).
6. Lower the adapter speed.

## Pitfalls

- Using `sudo` to work around permissions instead of fixing udev rules.
- Wrong target script: flash programming fails or behaves oddly.
- Configuration file names and command spellings change between OpenOCD versions (older releases use `adapter_khz`). Check your version's manual.
- Leaving a halted session holding the chip and believing the firmware hangs.

## Related

- [[swd-and-jtag]]
- [[remote-debugging-with-gdb]]
- [[procedure-new-board-bring-up]]
- [[procedure-recover-unresponsive-board]]
- [[flash-memory-and-wear]]
