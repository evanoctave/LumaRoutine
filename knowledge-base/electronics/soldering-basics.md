---
id: kb-soldering-basics
title: Soldering Basics
type: note
domain: electronics
tags: [soldering, assembly, safety]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [hand soldering]
sources: [tb-5-15-hardware-troubleshooting-and-bring-up]
---

# Soldering Basics

Soldering joins metals with a lower-melting alloy that wets both surfaces. A good joint needs clean metal, flux to remove oxide, and enough heat in **both** the pad and the lead: heat the joint, then feed solder into the joint, not onto the iron tip.

## Materials

| Item | Note |
|---|---|
| Sn63/Pb37 | Eutectic, melts at 183 C; easy to use; contains lead |
| SAC305 (tin-silver-copper) | Lead-free, melts around 217-220 C |
| Flux | Add it for drag soldering, rework and any reluctant joint |
| Iron tip | Chisel shape transfers heat better than a needle point |

A common starting tip temperature is about 320 C for leaded and 350 C for lead-free; adjust for tip, pad size and solder maker's advice.

## Through-hole joint

1. Tip touching pad and lead together, 1 to 2 seconds.
2. Feed solder until a concave fillet forms.
3. Remove solder, then iron; keep the part still while it freezes.

## Surface-mount two-pad part

Tin one pad, slide the part in while that pad is molten, solder the other pad, then touch up the first.

## Reading a joint

| Looks like | Meaning |
|---|---|
| Smooth concave fillet | Good (lead-free is duller than leaded) |
| Ball sitting on the pad | Pad or lead not hot or not clean |
| Grainy, cracked | Moved while freezing, or too cold |
| Bridge | Too much solder; add flux and use braid |

## Safety and care

Eye protection, fume extraction or ventilation (flux fumes irritate the airways), wash hands after handling lead, iron always in its stand, electrostatic discharge (ESD) precautions for sensitive parts. Leave the tip tinned when idle.

## Pitfalls

- Turning the temperature up instead of using a bigger tip: lifted pads.
- Electrolytic capacitor, diode or integrated circuit fitted backwards.
- Big ground-plane pads that sink heat and give cold joints.
- Soldering a powered board.

## Related

- [[esd-protection]]
- [[pcb-layout-basics]]
- [[design-for-test-and-bring-up]]
- [[multimeter-usage]]
