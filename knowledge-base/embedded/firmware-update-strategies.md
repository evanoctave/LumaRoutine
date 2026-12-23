---
id: kb-firmware-update-strategies
title: Firmware Update Strategies
type: note
domain: embedded
tags: [ota, update, bootloader]
difficulty: 3
status: draft
prerequisites: [kb-bootloaders]
next: [kb-firmware-signing]
verified: false
updated: 2026-12-23
aliases: [OTA, DFU, A/B update]
sources: [tb-4-16-ota-firmware-updates]
---

# Firmware Update Strategies

A firmware update strategy is the rule for replacing the running image so that **any** interruption (power loss, dropped link, bad image) leaves a device that still boots. OTA means over-the-air: the image arrives by a radio or network link.

## Layouts

| Strategy | Flash cost | Power-loss behaviour | Rollback |
|---|---|---|---|
| In-place overwrite by bootloader | 1 slot | Application broken until the update is redone | No |
| Staging slot then copy | 2 slots | Copy restarts from intact staging image | Only if the old image was saved |
| A/B slots (run from either) | 2 slots | Old slot untouched | Yes |
| Swap slots (with scratch area) | 2 slots + scratch | Swap resumes using a progress record | Yes |

A/B slots on a part without address remapping need each image linked for its own address, or position-independent code.

## Trial boot with rollback

```mermaid
stateDiagram-v2
    [*] --> Confirmed
    Confirmed --> Downloaded: image received and verified
    Downloaded --> Trial: bootloader selects new slot
    Trial --> Confirmed: self-test passes, app confirms
    Trial --> RolledBack: reset before confirm
    RolledBack --> Confirmed: old slot boots
```

The new image must confirm itself; "it started" is not success. A sensible self-test includes being able to receive the **next** update.

## Order of operations

1. Check size and target hardware identifier before erasing anything.
2. Write to the inactive slot.
3. Read back and verify integrity (cryptographic hash) and authenticity (digital signature).
4. Only then commit the metadata that selects the new image, with a single final write or a journaled record.
5. Watchdog on during the trial, so a hang triggers rollback.

## Pitfalls

- Using a cyclic redundancy check (CRC) as security. It catches corruption, not forgery.
- A metadata record that is half written after power loss and read as valid.
- Accepting an older, vulnerable image: keep a monotonic version check if that matters.
- Persistent settings format changed by the new image, so rollback reads data it cannot parse.
- Never testing power cuts. Cut power at many points during an update and confirm the device boots each time.
- Signature key embedded in the device as a private key. Devices hold only the public key.

## Related

- [[bootloaders]]
- [[firmware-signing]]
- [[secure-boot]]
- [[flash-memory-and-wear]]
- [[watchdog-timers]]
- [[protocol-versioning]]
- [[semantic-versioning]]
