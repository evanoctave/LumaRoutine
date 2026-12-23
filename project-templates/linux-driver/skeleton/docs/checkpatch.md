# checkpatch and kernel style

`checkpatch.pl` is the kernel's style checker. It lives in `scripts/` of the kernel source, and
many distribution header packages include it:

```sh
make checkpatch                      # uses $(KDIR)/scripts/checkpatch.pl
make modules W=1                     # extra compiler warnings
```

- Fix ERROR and WARNING. CHECK messages (`--strict`) are advice; judge each one.
- `--no-tree` is needed because this code is outside the kernel source.
- It warns about things upstream cares about; an out-of-tree module has no reason to ignore them.
- The spelling and `MAINTAINERS` checks depend on files that a header package may not ship.
- `sparse` (`make C=2 modules`, if installed) finds wrong use of `__user` pointers.
- Before sending anything upstream, read `Documentation/process/submitting-patches.rst` and
  `coding-style.rst` in the kernel source.
