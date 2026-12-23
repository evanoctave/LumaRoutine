# Commands run after connecting to a halted target:  make gdb
# Stop at main, and stop on any exception that nobody handles.
break main
break Default_Handler
continue
# Useful next:  next, step, finish, info registers, x/8wx $sp, p/x *(unsigned *)0xE000ED28
# (0xE000ED28 is CFSR, the Configurable Fault Status Register of ARMv7-M.)
