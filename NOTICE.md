# Third-party notices and credits

## TriUnit Recomp — credit
The Williams ADPCM sound board of this project (6809 + YM2151 + OKI MSM6295 + DAC: memory map, bank switching, command latch) follows the reference of
**TriUnit Recomp**, <https://github.com/macielrecomp/triunit-recomp>, Copyright (c) 2026, TriUnit Recomp contributors, **BSD-3-Clause**.
Many thanks to its authors. Their licence text is in `third_party/triunit/LICENSE`.

## MAME
`src/tms34010_core.cpp`, `src/34010*.hxx`, `src/fld.inc`, `src/tbl.inc`, `src/ops.inc`, `src/class_decl.inc`, `src/tms34010_regs.h`: derived from the TMS34010
core of MAME (Alex Pasadyn, Zsolt Vasvari, Aaron Giles), **BSD-3-Clause**. The MAME framework was removed and a minimal bus / IRQ / I/O layer added.
`src/blitter.cpp` and parts of `src/tunit.cpp` (memory map, DMA registers, graphics ROM order, protection): based on `midtunit_v.cpp`, `midtunit.cpp` and
`midtunit_m.cpp` of MAME (BSD-3-Clause, same authors). Full licence: `third_party/mame/LICENSE`.

## ymfm
`src/ymfm/`: YM2151 emulator **ymfm** by Aaron Giles, **BSD-3-Clause**. Licence: `src/ymfm/LICENSE`.

## SDL2
The front-end uses SDL2 (zlib licence), linked dynamically; the macOS and Windows packages include the SDL2 library.

## Command list
The move lists (`src/cmdlist.h`) were typed from public fan wikis, not from the game: **MKKomplete** (arcade version,
<https://icemantraveler.github.io/mkksg>) and **MK Nexus**. Credit to their authors.

## What is NOT in this project
No ROMs and nothing derived from them. The menu font, title screen, Color Edit data and icon are generated from the player's own ROM at run time
(`src/romfont.cpp` only holds the *addresses* of the glyphs inside the graphics ROM; `src/romdata.cpp` runs the game headless to capture the rest).
See `DISCLAIMER.md`.
