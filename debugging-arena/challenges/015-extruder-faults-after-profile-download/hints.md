# Hints

## Hint 1
Run it under gdb (`make gdb-server`) with a breakpoint on `Default_Handler`, then `bt`. On a
Cortex-M the core pushed eight words before entering the handler; `x/8wx $msp` shows them, the
seventh is the program counter at the fault.

## Hint 2
The program counter is not a code address, and you can read its value in another form if you
think about what the host just sent. Which call used it? Find where that pointer is stored and
`watch` it from the start of `main`.

## Hint 3
Look in `build/extruder.map` at what sits directly below the damaged object in `.bss`. Then
read every check that is applied to a write into it, across both files that apply one, and ask
which case neither covers.
