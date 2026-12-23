# Kernel debugging of a QEMU guest started with -s (GDB server on localhost:1234) and, so that
# breakpoints stay where you put them, "nokaslr" on the guest kernel command line. Run on the host:
#   gdb-multiarch -x kernel-vm.gdb /path/to/the/guest/kernel/vmlinux
# vmlinux must be the exact kernel the guest runs, with debug information.
set pagination off
target remote :1234
# Module symbols: read the address in the guest from /sys/module/<module>/sections/.text, then
#   add-symbol-file /path/to/the/module.ko <that address>
