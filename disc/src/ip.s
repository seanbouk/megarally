/*
  Boot, main CPU side (IP). Waits for the sub CPU to load GAME.BIN from the disc into Word RAM,
  copies the game's main program (its first 32KB at most) to work RAM at 0xFF8000 and jumps there.
  The whole screen's colour says how far loading has got (docs/dev-setup.md, "If it won't start").
*/

.section .text

#include <macros.s>
#include <system.macros.s>
#include <main/memmap.def.h>
#include <main/gate_arr.def.h>

  DISABLE_INTERRUPTS
  lea      0xFFFD00, sp
  move.w   #0x8004, 0xC00004
  move.w   #0x8124, 0xC00004    /* display off, vblank interrupt on */
  move.w   #0x8700, 0xC00004
  move.l   #vblank, EXVEC_LEVEL6
  ENABLE_INTERRUPTS

  /* the BIOS leaves Word RAM with us: hand it over for loading, then wait for "loaded" */
3:bset     #GA_BIT_DMNA, GA_REG_MEMMODE+1
  btst     #GA_BIT_DMNA, GA_REG_MEMMODE+1
  beq      3b
1:move.w   GA_REG_COMSTAT0+2, d0         /* the sub CPU's step, 0-4; 8 more if it has had to try again */
  and.w    #15, d0
  add.w    d0, d0
  lea      colours(pc), a0
  move.l   #0xC0000000, 0xC00004
  move.w   (a0,d0.w), 0xC00000
  cmp.w    #0x4C44, GA_REG_COMSTAT0
  bne      1b
2:btst     #GA_BIT_RETURN_2M, GA_REG_MEMMODE+1
  beq      2b

  DISABLE_INTERRUPTS
  lea      0x200000, a0
  lea      0xFFFF8000, a1
  move.w   #0x7000 / 4 - 1, d0
1:move.l   (a0)+, (a1)+
  dbra     d0, 1b
  jmp      0xFFFF8000

colours:   /* blue: sub CPU not started; purple: reading the file list; light blue: SUB.BIN; yellow: GAME.BIN; green: done. Red: trying again */
  .word    0x800, 0x808, 0xEA0, 0x0EE, 0x0A0, 0x0A0, 0x0A0, 0x0A0
  .word    0x00E, 0x00E, 0x00E, 0x00E, 0x00E, 0x00E, 0x00E, 0x00E

vblank:
  bset     #GA_BIT_RAISE_INT2, GA_REG_RESET   /* the CD BIOS and the file loader need this */
  rte
