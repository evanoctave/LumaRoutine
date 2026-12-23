# Attach gdb-multiarch to a gdbserver or to QEMU's built-in stub.
# On the board:   gdbserver :1234 /usr/local/bin/{{project_slug}} -l <led>
# Or under QEMU:  qemu-aarch64 -g 1234 -L /usr/aarch64-linux-gnu build/cross-aarch64/{{project_slug}} -d build/cross-aarch64/fake-leds-app -l demo -n 1 -p 1
# Then here:      gdb-multiarch -x debug/remote.gdb build/cross-aarch64/{{project_slug}}
# For a board, change the address to <board>:1234. gdbserver has no authentication: use it only
# on a network you trust, or forward the port over SSH (ssh -L 1234:localhost:1234 ...).
set pagination off
set sysroot /usr/aarch64-linux-gnu
target remote localhost:1234
break blink_run
continue
backtrace
