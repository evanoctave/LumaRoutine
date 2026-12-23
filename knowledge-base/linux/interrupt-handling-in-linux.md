---
id: kb-interrupt-handling-in-linux
title: "Interrupt handling in Linux"
type: note
domain: linux
tags: [linux, kernel, interrupts]
difficulty: 4
status: draft
prerequisites: [kb-interrupts-vs-polling, kb-kernel-synchronization]
next: [kb-linux-scheduling]
verified: false
updated: 2026-12-23
aliases: ["threaded IRQ", "top half and bottom half"]
sources: [tb-6-08-device-drivers, tb-4-05-interrupts]
---

# Interrupt handling in Linux

Linux splits interrupt work in two. The **hard handler** (top half) runs immediately, cannot sleep, and should only check the device, silence the source and hand off. The **deferred part** (bottom half) does the rest later.

| Deferral mechanism | Context | May sleep |
|---|---|---|
| Threaded handler | dedicated kernel thread | yes |
| Workqueue | kernel worker thread | yes |
| Softirq (networking, block) | softirq | no |
| Tasklet | softirq | no; discouraged in new code |

For device drivers, a threaded interrupt is the usual default, especially for devices on slow buses such as I2C whose transfers sleep.

```c
#include <linux/interrupt.h>

static irqreturn_t demo_thread(int irq, void *data)
{
	/* may sleep: read the device over I2C or SPI here */
	return IRQ_HANDLED;
}

int demo_setup_irq(struct device *dev, int irq, void *priv)
{
	/* NULL hard handler requires IRQF_ONESHOT: the line stays
	 * masked until demo_thread returns. */
	return devm_request_threaded_irq(dev, irq, NULL, demo_thread,
					 IRQF_ONESHOT, "demo", priv);
}
```

| Return value | Meaning |
|---|---|
| `IRQ_HANDLED` | this device raised it and it was serviced |
| `IRQ_NONE` | not mine (needed on shared lines) |
| `IRQ_WAKE_THREAD` | hard handler asks for the threaded part |

`devm_` functions release the resource automatically when the driver detaches. The interrupt number and trigger type normally come from the [[device-tree]]. `/proc/interrupts` shows per-CPU counts and is the first check for "does my interrupt fire?".

User space cannot attach a handler; it can only block or poll on a file descriptor that a driver wakes, such as a GPIO edge event.

## Pitfalls

- Sleeping in the hard handler.
- Not clearing the source in the device: a level-triggered line fires again at once, until the kernel disables it with "nobody cared".
- Requesting the interrupt before the data the handler uses is initialised.
- Returning `IRQ_HANDLED` unconditionally on a shared line, hiding faults.
- Using a freed structure because work was still queued at removal. Cancel it first.
- Expecting bounded latency from a standard kernel; hard real-time needs `PREEMPT_RT` and measurement, or a microcontroller.

## Related

[[isr-design-rules]] · [[interrupts-vs-polling]] · [[kernel-synchronization]] · [[interrupt-latency]] · [[device-tree]] · [[debouncing]] · [[linux-scheduling]]
