---
id: kb-device-tree
title: "Device tree"
type: note
domain: linux
tags: [linux, embedded, device-tree]
difficulty: 3
status: draft
prerequisites: [kb-linux-boot-process]
next: [kb-linux-userspace-gpio-i2c-spi]
verified: false
updated: 2026-12-23
aliases: ["DTS", "DTB", "devicetree"]
sources: [tb-6-08-device-drivers, tb-6-09-embedded-linux-and-cross-compilation]
---

# Device tree

A device tree is a data description of hardware that the CPU cannot discover by itself: which peripherals exist, at what addresses, on which interrupts and pins. The bootloader passes it to the kernel, so one kernel image can serve many boards. PCI and USB devices announce themselves and normally need no entry.

| File | Meaning |
|---|---|
| `.dtsi` | shared include, usually per SoC (system on chip) |
| `.dts` | one board; includes the `.dtsi` and overrides it |
| `.dtb` | compiled blob that is loaded at boot |
| `.dtbo` | overlay applied on top of a base tree |

A board-level fragment (illustrative: an LM75-type temperature sensor at I2C address 0x48; the bus label `&i2c1` depends on the SoC files):

```dts
&i2c1 {
    status = "okay";
    clock-frequency = <100000>;

    temperature-sensor@48 {
        compatible = "national,lm75";
        reg = <0x48>;
    };
};
```

| Property | Meaning |
|---|---|
| `compatible` | string(s) matched against a driver, most specific first |
| `reg` | address (and size) on the parent bus |
| `status` | `"okay"` enables; `"disabled"` hides |
| `interrupts`, `interrupt-parent` | which line of which interrupt controller |
| `#address-cells`, `#size-cells` | how many 32-bit cells a child's `reg` uses |

A driver binds by listing the same string, and its probe function runs for each enabled matching node:

```c
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/platform_device.h>

static int demo_probe(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "matched\n");
	return 0;
}

static const struct of_device_id demo_of_match[] = {
	{ .compatible = "example,demo" },
	{ }
};
MODULE_DEVICE_TABLE(of, demo_of_match);

static struct platform_driver demo_driver = {
	.probe = demo_probe,
	.driver = { .name = "demo", .of_match_table = demo_of_match },
};
module_platform_driver(demo_driver);
MODULE_LICENSE("GPL");
```

The required properties of each device are defined by its binding document under `Documentation/devicetree/bindings/` in the kernel source. Compile with `dtc -@ -I dts -O dtb`; inspect the live tree with `dtc -I fs /proc/device-tree`.

## Pitfalls

- Forgetting `status = "okay"`: no error, the driver never probes.
- A typo in `compatible` also fails silently.
- Unit address after `@` not matching `reg`.
- Pin multiplexing left in the wrong function.
- Editing the `.dtb` source you think is used while the bootloader loads another file.

## Related

[[linux-boot-process]] · [[uboot-overview]] · [[kernel-modules]] · [[linux-userspace-gpio-i2c-spi]] · [[i2c]] · [[memory-mapped-io]] · [[interrupt-handling-in-linux]]
