# {{project_name}}: architecture

{{description}}

## Context

Userspace programs talk to the driver through `/dev/{{project_slug}}` (mode 0600, root only).
No hardware is involved yet.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `src/chardev.c` | Module init and exit, file operations, locking | kernel APIs, the two headers |
| `include/{{project_slug}}_ioctl.h` | ABI shared with user space | uapi headers |
| `include/chardev_logic.h` | Decisions with no kernel dependency | nothing |
| `user/device_test.c` | End-to-end checks against a loaded module | the ioctl header |
| `tests/test_logic.c` | Host unit tests | the logic header |

## Data flow

```mermaid
flowchart LR
    app[User program] -->|read, write, ioctl| vfs[VFS]
    vfs --> ops[file_operations]
    ops -->|under chardev_lock| buf[Kernel buffer]
```

## Decisions

- Misc device: one minor number, no class or cdev bookkeeping. Move to `cdev` or a bus driver
  (platform, I2C, SPI) when there is real hardware. See [adr/](adr/).
- One global mutex: simple and correct; all openers share one buffer.

## Risks

| Risk | Effect | How we would notice | Mitigation |
|---|---|---|---|
| Kernel API changes | Build fails on a new kernel | CI, DKMS log | Build against each target kernel |
| ioctl layout changes | Old programs break | `device_test` in the VM | Add new commands, never alter old |
| Unchecked user input | Memory corruption | Review, KASAN | Use the bounded copy helpers |
