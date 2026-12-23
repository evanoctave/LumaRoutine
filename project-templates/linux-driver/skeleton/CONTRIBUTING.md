# Contributing to {{project_name}}

```sh
make KDIR=/path/to/kernel/build && make test && make test SAN=1
make checkpatch
```

- One logical change per pull request, on a branch from `main`.
- Put testable decisions in `include/chardev_logic.h` with a test that fails without the change.
- Say in the pull request which kernel version you built against and whether you loaded the
  module (only in a VM, see `docs/testing-in-a-vm.md`).
- Add user-visible changes under "Unreleased" in `CHANGELOG.md`.
