#!/usr/bin/env python3
"""Static check for the lab: every byte the ELF asks a programmer to load must be in flash.

Usage: check_elf.py FILE.elf FLASH_BASE FLASH_SIZE

A loadable segment (PT_LOAD) with file bytes is something a flash programmer - or QEMU's ELF
loader - writes at the segment's *load* address (p_paddr, the LMA). On a microcontroller only
flash keeps its contents without power, so a segment whose load address is in RAM means the
image depends on a loader that will not exist at power-on. This script fails in that case.

Exit status: 0 ok, 1 check failed, 2 usage or file error. Standard library only.
"""
from __future__ import annotations

import struct
import sys

PT_LOAD = 1


def main(argv: list[str]) -> int:
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    path = argv[1]
    flash_base = int(argv[2], 0)
    flash_end = flash_base + int(argv[3], 0)
    try:
        with open(path, "rb") as fh:
            data = fh.read()
    except OSError as exc:
        print(f"check_elf: {exc}", file=sys.stderr)
        return 2
    if len(data) < 52 or data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        print(f"check_elf: {path} is not a 32-bit little-endian ELF file", file=sys.stderr)
        return 2

    # ELF32 header: e_phoff at offset 28, e_phentsize at 42, e_phnum at 44.
    (e_phoff,) = struct.unpack_from("<I", data, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)
    bad = 0
    total = 0
    for i in range(e_phnum):
        p_type, _p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, _flags, _align = \
            struct.unpack_from("<8I", data, e_phoff + i * e_phentsize)
        if p_type != PT_LOAD or p_filesz == 0:
            continue
        total += p_filesz
        where = f"segment {i}: {p_filesz} bytes, load address 0x{p_paddr:08X}, run address 0x{p_vaddr:08X}"
        if p_paddr < flash_base or p_paddr + p_filesz > flash_end:
            print(f"FAIL (static): {where}")
            print("               its load address is outside flash "
                  f"[0x{flash_base:08X}, 0x{flash_end:08X}): nothing can put those bytes there at power-on")
            bad += 1
        else:
            print(f"ok   (static): {where}")
    if total == 0:
        print("FAIL (static): the ELF has no loadable bytes at all")
        bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
