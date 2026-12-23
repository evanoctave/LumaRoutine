---
id: kb-udev-rules
title: "udev rules"
type: note
domain: linux
tags: [linux, udev, devices]
difficulty: 2
status: draft
prerequisites: [kb-virtual-filesystem-and-devfs, kb-permissions-and-capabilities]
next: [kb-systemd-units]
verified: false
updated: 2026-12-23
aliases: ["udevadm"]
sources: [tb-6-08-device-drivers, tb-6-15-systemd-and-service-management]
---

# udev rules

udev is the user-space daemon that reacts when the kernel announces a device being added or removed. Its rules set permissions and ownership of `/dev` nodes, add stable symbolic link names and start actions. The usual embedded use: open a debug probe or serial adapter without `sudo`, under a name that does not change between plug-ins.

Put local rules in `/etc/udev/rules.d/`, for example `99-local.rules`:

```text
# ST-LINK/V2-1 (USB ID 0483:374b): accessible to the logged-in user
SUBSYSTEM=="usb", ATTR{idVendor}=="0483", ATTR{idProduct}=="374b", TAG+="uaccess", MODE="0660", GROUP="plugdev"

# Its virtual serial port gets a stable name, /dev/stlink-vcp
SUBSYSTEM=="tty", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="374b", SYMLINK+="stlink-vcp"
```

`TAG+="uaccess"` takes effect only in a file that sorts before systemd's `73-seat-late.rules`, so use a name such as `70-local.rules` when relying on it; `GROUP=` works from any number. The `plugdev` group exists on Debian-family systems but not everywhere.

| Syntax | Meaning |
|---|---|
| `==`, `!=` | match condition |
| `=`, `+=`, `:=` | assign, append, assign and forbid later change |
| `ATTR{x}` | sysfs attribute of this device |
| `ATTRS{x}` | attribute of this device or a parent; all `ATTRS` in one rule must match the same parent |
| `ENV{x}` | device property |

| Command | Purpose |
|---|---|
| `udevadm info -a -n /dev/ttyACM0` | attributes you can match, per parent level |
| `udevadm monitor --udev --property` | watch events live |
| `sudo udevadm control --reload` | reread rules |
| `sudo udevadm trigger` | replay events for present devices |
| `udevadm test $(udevadm info -q path -n /dev/ttyACM0)` | dry run showing which rules apply |

`/dev/serial/by-id/` already provides stable serial names on many distributions; check it before writing a rule.

## Pitfalls

- Using `=` where `==` was meant, turning a match into an assignment.
- Mixing attributes from two different parents in one rule.
- Forgetting to replug or trigger after reloading.
- Long-running programs in `RUN+=`: udev kills them. Start a [[systemd-units|systemd unit]] instead.
- `MODE="0666"` everywhere, which gives every local user raw access to the device.

## Related

[[virtual-filesystem-and-devfs]] · [[sysfs-and-procfs]] · [[permissions-and-capabilities]] · [[systemd-units]] · [[openocd-and-debug-probes]] · [[usb-basics]]
