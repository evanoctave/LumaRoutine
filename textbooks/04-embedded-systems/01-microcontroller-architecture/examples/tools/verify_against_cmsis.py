#!/usr/bin/env python3
"""Cross-check the peripheral table of memmap.c against the vendored CMSIS headers.

Reads the output of `addr2region --dump` on stdin. For every row it checks

  * the base address against `<NAME>_BASE` in stm32f446xx.h (device peripherals) or
    core_cm4.h (core peripherals), evaluating the macro expressions the headers use;
  * the RCC enable bit against `RCC_<ENR>_<BIT>_Pos` in stm32f446xx.h.

Rows whose base macro is given as "-" have no CMSIS macro (FPB, ETM, ROM table) and are
reported as skipped. Exit status 0 = every checkable row matches.

Usage: ./addr2region --dump | python3 tools/verify_against_cmsis.py <stm32f446xx.h> <core_cm4.h>
"""
from __future__ import annotations

import re
import sys

DEFINE = re.compile(r"^\s*#define\s+(\w+)\s+(.+?)\s*(?:/\*.*)?$")
INT_SUFFIX = re.compile(r"\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b")
SAFE_EXPR = re.compile(r"^[0-9a-fA-FxX\s()+\-*|<&]+$")


def load_defines(path: str) -> dict[str, str]:
    """Return {macro: replacement text} for the object-like macros in a header."""
    out: dict[str, str] = {}
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = DEFINE.match(line)
            if m:
                out.setdefault(m.group(1), m.group(2))
    return out


def evaluate(name: str, defines: dict[str, str], depth: int = 0) -> int:
    """Expand a macro to an integer by recursive substitution of other macros."""
    if depth > 12:
        raise ValueError(f"macro expansion too deep at {name}")
    text = defines[name]
    text = INT_SUFFIX.sub(r"\1", text)                      # 0x40000000UL -> 0x40000000
    for ident in set(re.findall(r"\b[A-Za-z_]\w*\b", text)):
        if re.fullmatch(r"0[xX][0-9a-fA-F]+", ident):
            continue
        if ident not in defines:
            raise ValueError(f"{name}: unknown identifier {ident}")
        text = re.sub(rf"\b{ident}\b", str(evaluate(ident, defines, depth + 1)), text)
    if not SAFE_EXPR.match(text):
        raise ValueError(f"{name}: refusing to evaluate {text!r}")
    return int(eval(text, {"__builtins__": {}}, {}))        # arithmetic on literals only


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    defines = load_defines(argv[2])          # core first ...
    defines.update(load_defines(argv[1]))    # ... device header wins on a name clash
    checked = skipped = failed = 0
    for raw in sys.stdin:
        cols = raw.rstrip("\n").split("\t")
        if len(cols) != 8:
            print(f"FAIL malformed row: {raw!r}")
            failed += 1
            continue
        name, base_s, _size, _bus, enr, bit_s, en_name, base_macro = cols
        base = int(base_s, 16)
        macro = base_macro or f"{name}_BASE"
        if macro == "-":
            skipped += 1
            print(f"skip {name}: no CMSIS base macro (address from the Armv7-M ARM)")
        else:
            try:
                want = evaluate(macro, defines)
            except (KeyError, ValueError) as exc:
                print(f"FAIL {name}: cannot evaluate {macro}: {exc}")
                failed += 1
                continue
            checked += 1
            if want != base:
                print(f"FAIL {name}: table says 0x{base:08X}, {macro} is 0x{want:08X}")
                failed += 1
        if enr != "-":
            pos_macro = f"RCC_{enr}_{en_name}_Pos"
            try:
                want_bit = evaluate(pos_macro, defines)
            except (KeyError, ValueError) as exc:
                print(f"FAIL {name}: cannot evaluate {pos_macro}: {exc}")
                failed += 1
                continue
            checked += 1
            if want_bit != int(bit_s):
                print(f"FAIL {name}: table says bit {bit_s}, {pos_macro} is {want_bit}")
                failed += 1
    print(f"verify_against_cmsis: {checked} values checked, {skipped} rows skipped, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
