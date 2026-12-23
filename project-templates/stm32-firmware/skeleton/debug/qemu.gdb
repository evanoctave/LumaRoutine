# Emulator: run "make SMOKE=1 qemu-gdb-server" in another terminal, then "make SMOKE=1 qemu-gdb".
target remote 127.0.0.1:1234
break main
break Default_Handler
continue
