# Real board: run "make openocd" in another terminal, then "make gdb".
target extended-remote 127.0.0.1:3333
monitor reset halt
load
monitor reset halt
break main
break Default_Handler
continue
