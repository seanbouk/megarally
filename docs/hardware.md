# Hardware notes

Mostly working knowledge from the chat, with rounded figures. Check anything critical against the official manuals or on hardware. Lines marked [source] were looked up; links are at the bottom.

## Layers

Two scrolling planes (A and B) plus sprites. Every tile and sprite has a priority bit. Back to front:

1. Backdrop colour
2. Plane B, low priority
3. Plane A, low priority
4. Sprites, low priority
5. Plane B, high priority
6. Plane A, high priority
7. Sprites, high priority

Plan: track on B low, cars and furniture as low sprites, canopy on A high. The HUD can be high sprites, or the window, which replaces part of plane A.

Shadow/highlight mode could give car shadows and dappled light. Plane shading works per 8x8 tile, so dapples would be blocky.

## Plane sizes

Both planes share one size setting. 64x64 tiles is 512x512 pixels. 128x32 is 1024x256: more room for sharp bends, less height for road rows.

## Scrolling

- Horizontal: one value per plane, per 8-pixel row or per scanline. It comes from a table in VRAM, with no interrupts needed.
- Vertical: one value per plane, or one per 16-pixel column. Changing it down the screen needs line interrupts.
- Changing vertical scroll on each line stretches or squashes a plane. Gunstar Heroes' title screen does this. [source]
- Nothing in the plane hardware narrows a line. Width has to come from the art.

Costs and catches:

- Whole-plane vertical scroll on every line is cheap: one value per plane.
- With column tilt on, one plane needs 20 values per update. About 18 fit in a scanline, so update every two or more lines.
- Tilting both planes needs 40 values, which is over two lines.
- Column edges move with the fine horizontal scroll, so line scrolling makes them ragged. Fine at small tilts.
- The leftmost column glitches when column and horizontal scrolling are combined. Mask it. [source]

## Bandwidth

- VRAM copy is roughly 7KB per NTSC vblank at 320 wide. PAL gets noticeably more.
- Full-screen 320x224 is about 35KB, so about 5 frames per update, or 12fps. This is why the chip isn't drawing the floor.
- A 64x64 car is 2KB. At 30fps there's room for around six redraws, less whatever else needs copying.

## Mega CD side

- The scaling/rotation chip renders into Word RAM, then the result is copied to VRAM.
- It needs Word RAM in 2M mode, where only one side can use the memory at a time. [source]
- It works per line with a start point and a step, so it can scale, rotate and skew.
- 512KB program RAM, 256KB Word RAM.

## Sprite limits (320 wide)

- 80 on screen, 20 per scanline, 320 sprite pixels per scanline.
- Biggest hardware sprite is 32x32, so a 64x64 car uses four.

## Still to find out

- How Batman Returns really draws its road. No technical breakdown turned up. Check an emulator's VRAM viewer: if the road tiles change every frame, the chip is drawing them.
- How the four 16-colour palettes get split between track, canopy, car and HUD.

## Sources

- Vertical scaling: https://rasterscroll.com/mdgraphics/graphical-effects/vertical-scaling/
- Column scrolling and the left column bug: https://rasterscroll.com/mdgraphics/graphical-effects/row-column-scrolling/
- Word RAM modes (forum post): https://forums.sonicretro.org/posts/1098383

## Confirmed or measured in Ascent (December 2026)

Ascent (github.com/seanbouk/ascent) was a Descent demake spike on the same toolchain. These
come from Genesis Plus GX source, Megadev, and discs run in Genesis Plus GX (PAL, EU BIOS).
None are from hardware yet. Full write-up: `docs/lessons-from-ascent.md`.

- **DMA from Word RAM, measured (H32, PAL, emulator):** one vblank DMA period moved 17 columns
  of 20 tiles (about 10.9KB); blanking the unused lines above and below a 160-line picture
  raised that to 27 columns (about 17KB). H40 moves more per line than H32. NTSC has far less
  vblank: the same 20KB image needed about 5 periods.
- **Word RAM DMA quirk:** the first word written is stale and the last source word is
  dropped. Start the source 2 bytes in and write the first word by hand.
- **1M mode cell image:** main CPU 0x220000-0x22FFFF reads the sub CPU's linear 4bpp bitmap
  (256-byte pitch, high nibble = left pixel, at sub 0x0C0000) as VDP tiles, column-major, 32
  tiles to a column. Good for sub-CPU-drawn sprites (not the printed car, which needs 2M mode).
- **1M bank swap:** the sub CPU writes MODE=1 plus RET; DMNA clears when the swap completes.
- **2M handshake:** main sets DMNA and waits for it to read 1 to give Word RAM to the sub CPU;
  the sub CPU sets RET to give it back; the main CPU waits for RET=1.
- **The graphics ASIC needs 2M Word RAM.** The main CPU can copy a finished image into work
  RAM and hand Word RAM straight back (20KB took about 13ms), so the sub CPU never waits.
- **ASIC tricks that worked:** a texture in a stamp map with transparent stamps around it and
  repeat off draws only its own shape; underwrite priority mode writes only empty pixels, so
  drawing front to back gives occlusion. ASIC lines are affine (start + step), so perspective
  needs narrow strips. Genesis Plus GX doesn't model ASIC slowdown from sub CPU Word RAM
  access, so real ASIC time may be up to about 2x.
- **A VDP copy can't cross a 128KB boundary in its source.** Data that straddles 0x220000 in Word
  RAM comes out garbled, so the car frames start exactly there.
- **The BIOS leaves Word RAM with the main CPU.** Set DMNA from the main CPU before the sub CPU
  loads files into it (found in Mega rally; the load stalls otherwise).
- **0xA12006** holds the hblank interrupt vector's low word; set it to 0xFD0C before enabling
  hblank interrupts or they jump into garbage.
- **A VDP register write between an address command and its data** (VRAM, CRAM or scroll RAM)
  corrupts the write
  (watch interrupt handlers that touch VDP registers).
- **Counting hblank interrupts to find a line drifts** if interrupts are ever masked; read the
  VDP's line counter instead.
- **A plane entry of 0 draws tile 0.** Point empty entries at a blank tile.
- **Shadow mode:** needs both planes low priority at a pixel; a blank high-priority tile on
  either plane cancels it.
- **Sub CPU 68000 costs (Moira, no wait states assumed):** DIVS/DIVU about 140-160 cycles;
  MULS about 70; a projected vertex about 930 cycles; polygon fill about 780 cycles an edge,
  62 a span, 14 a pixel. Setup and memory traffic dominate small loops more than multiplies.
- **The CD BIOS expects INT2 on the sub CPU every vblank:** the main CPU's vblank handler
  sets bit 0 of 0xA12000.

## Handing over Word RAM
Set DMNA (main) or RET (sub) **in a loop until it reads back set**, never once. Setting RET once did nothing on Sean's Mega SD (30 December),
though the emulator always accepts it. The main CPU does it with interrupts off, so the sub CPU can't have given it back before we look.
