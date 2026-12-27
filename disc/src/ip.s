/*
  Boot, main CPU side (IP). Waits for the sub CPU to load GAME.BIN from the disc into Word RAM,
  copies the game's main program (its first 32KB at most) to work RAM at 0xFF8000 and jumps there.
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
1:cmp.w    #0x4C44, GA_REG_COMSTAT0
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

vblank:
  bset     #GA_BIT_RAISE_INT2, GA_REG_RESET   /* the CD BIOS and the file loader need this */
  rte
