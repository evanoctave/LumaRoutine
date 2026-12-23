---
id: kb-linux-userspace-gpio-i2c-spi
title: "GPIO, I2C and SPI from Linux user space"
type: note
domain: linux
tags: [linux, embedded, gpio, i2c, spi]
difficulty: 3
status: draft
prerequisites: [kb-file-descriptors, kb-i2c, kb-spi]
next: [kb-interrupt-handling-in-linux]
verified: false
updated: 2026-12-23
aliases: ["libgpiod", "i2c-dev", "spidev"]
sources: [tb-6-08-device-drivers, tb-6-09-embedded-linux-and-cross-compilation]
---

# GPIO, I2C and SPI from Linux user space

Linux exposes GPIO (general-purpose input/output), I2C (Inter-Integrated Circuit) and SPI (Serial Peripheral Interface) as character devices, so a program can drive simple hardware without a kernel driver: open the file, configure it with `ioctl`, transfer data.

| Bus | Node | Interface | Shell tools |
|---|---|---|---|
| GPIO | `/dev/gpiochipN` | GPIO uAPI (user-space API), normally through `libgpiod` | `gpiodetect`, `gpioinfo` |
| I2C | `/dev/i2c-N` | `i2c-dev` | `i2cdetect`, `i2cget` |
| SPI | `/dev/spidevB.C` (bus, chip select) | `spidev` | `spidev_test` (kernel source) |

The old `/sys/class/gpio` interface is deprecated. The `libgpiod` 1.x and 2.x C APIs and command syntax differ; check which version you have.

Read one register of an I2C device with a repeated start, which `I2C_RDWR` provides (Linux only):

```c
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <unistd.h>

int i2c_read_reg(const char *dev, uint16_t addr, uint8_t reg, uint8_t *val)
{
    int fd = open(dev, O_RDWR);
    if (fd < 0)
        return -1;

    struct i2c_msg msgs[2] = {
        { .addr = addr, .flags = 0,        .len = 1, .buf = &reg },
        { .addr = addr, .flags = I2C_M_RD, .len = 1, .buf = val  },
    };
    struct i2c_rdwr_ioctl_data xfer = { .msgs = msgs, .nmsgs = 2 };

    int rc = ioctl(fd, I2C_RDWR, &xfer);
    close(fd);
    return rc == 2 ? 0 : -1;   /* success returns the message count */
}
```

For SPI, set mode and speed with `SPI_IOC_WR_MODE` and `SPI_IOC_WR_MAX_SPEED_HZ`, then exchange full-duplex buffers with `SPI_IOC_MESSAGE(n)`.

## Pitfalls

- `addr` is the 7-bit address. A datasheet's 8-bit "write address" must be shifted right by one.
- `i2cdetect` probing can upset some devices.
- Using `i2c-dev` on a device already claimed by a kernel driver.
- Releasing a GPIO line (closing the request) does not guarantee it keeps its level.
- A missing node usually means the controller is disabled in the [[device-tree]] or the module is not loaded.
- User space has no hard timing guarantee, so do not bit-bang tight protocols. Check pin voltage limits before wiring.

## Related

[[i2c]] · [[spi]] · [[spi-modes]] · [[gpio-modes]] · [[device-tree]] · [[file-descriptors]] · [[udev-rules]] · [[level-shifting]] · [[procedure-debug-i2c-bus]]
