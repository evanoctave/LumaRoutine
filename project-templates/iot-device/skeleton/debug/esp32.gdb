# GDB commands for an ESP32 behind a JTAG probe. Not run by the template author.
# Simplest route: "idf.py openocd" in one terminal and "idf.py gdb" in another (ESP-IDF
# Programming Guide, "JTAG Debugging"). This file is for starting the Xtensa gdb by hand:
#   xtensa-esp32-elf-gdb -x debug/esp32.gdb build/{{project_slug}}.elf
# Check the probe, board file and pins in that guide for your board before connecting.
target remote :3333
monitor reset halt
# The ESP32 has two hardware watchpoints.
set remote hardware-watchpoint-limit 2
maintenance flush register-cache
thbreak app_main
continue
