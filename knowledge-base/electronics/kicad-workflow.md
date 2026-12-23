---
id: kb-kicad-workflow
title: KiCad Workflow
type: note
domain: pcb
tags: [kicad, eda, fabrication]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [KiCad]
sources: [tb-5-13-pcb-design-with-kicad]
---

# KiCad Workflow

KiCad is an open-source electronic design automation (EDA) suite: a schematic editor, a board editor and libraries of symbols and footprints. A **symbol** is the logical part in the schematic; a **footprint** is its copper land pattern on the printed circuit board (PCB). Each symbol must be assigned a footprint with matching pin numbers.

## Flow

```text
schematic -> annotate -> ERC -> assign footprints -> update PCB from schematic (F8)
   -> board setup (fab rules) -> outline, place, route -> fill zones (B) -> DRC
   -> 3D view and 1:1 print check -> Gerbers + drill files -> inspect in Gerber viewer -> order
```

ERC is the electrical rule check; DRC is the design rule check. Gerber files describe each board layer; drill files list the holes.

## Command line (KiCad 8 or later)

Not run here (KiCad was not installed); confirm options with `kicad-cli --help`.

```bash
kicad-cli sch erc --exit-code-violations board.kicad_sch
kicad-cli pcb drc --exit-code-violations board.kicad_pcb
kicad-cli pcb export gerbers -o fab/ board.kicad_pcb
kicad-cli pcb export drill -o fab/ board.kicad_pcb
```

## Repository hygiene

Commit `.kicad_pro`, `.kicad_sch`, `.kicad_pcb` and project-local libraries. Ignore backup archives and per-user `.kicad_prl`. Tag the commit that produced each fabrication order.

## Pitfalls

- Editing the board's nets by hand instead of changing the schematic and updating.
- Zones not refilled before export.
- Running DRC with default rules rather than the fabricator's capabilities.
- Missing edge-cut outline or an outline with gaps.
- Custom footprint drawn from the bottom view of a datasheet drawing, giving mirrored pins.
- Relying on global libraries that differ between machines; keep custom parts in the project.

Official documentation: <https://docs.kicad.org>.

## Related

- [[schematic-design-practices]]
- [[pcb-layout-basics]]
- [[pcb-stackup-and-layers]]
- [[reading-datasheets]]
- [[git-workflow]]
