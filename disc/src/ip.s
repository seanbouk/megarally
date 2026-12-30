/*
  Boot, main CPU side (IP). Waits for the sub CPU to load GAME.BIN from the disc into Word RAM,
  copies the game's main program (its first 32KB at most) to work RAM at 0xFF8000 and jumps there.
  The screen shows the build number, and its colour says how far loading has got (docs/dev-setup.md, "If it won't start").
*/

.section .text

#include <macros.s>
#include <system.macros.s>
#include <main/memmap.def.h>
#include <main/gate_arr.def.h>
#include <main/bios.def.h>

  DISABLE_INTERRUPTS
  lea      0xFFFD00, sp
  move.w   #0x8004, 0xC00004
  move.w   #0x8124, 0xC00004    /* display off, vblank interrupt on */
  move.w   #0x8700, 0xC00004
  move.l   #vblank, EXVEC_LEVEL6
  ENABLE_INTERRUPTS

  bsr      screen_on

  /* the BIOS leaves Word RAM with us: hand it over for loading, then wait for "loaded" */
3:bset     #GA_BIT_DMNA, GA_REG_MEMMODE+1
  btst     #GA_BIT_DMNA, GA_REG_MEMMODE+1
  beq      3b
  moveq    #0, d7                        /* 1 once the report is up */
1:move.w   GA_REG_COMSTAT0+2, d6         /* the sub CPU's step, 0-4; bit 8 if a read has ever failed */
  move.w   d6, d0
  and.w    #15, d0
  btst     #8, d6
  beq      8f
  moveq    #8, d0
8:add.w    d0, d0
  lea      colours(pc), a0
  move.l   #0xC0000000, 0xC00004
  move.w   (a0,d0.w), 0xC00000
  btst     #8, d6
  beq      4f
  tst.w    d7
  bne      4f
  lea      title(pc), a0
  move.l   #0x41840003, d0
  bsr      print
  moveq    #1, d7
  moveq    #0, d5
4:tst.w    d7
  beq      5f
  bsr      report_line
5:cmp.w    #0x4C44, GA_REG_COMSTAT0
  bne      1b
  move.w   #0, GA_REG_COMCMD0
  tst.w    d7
  beq      2f
  move.w   #250, d0                      /* it got there in the end: leave the report up for 5 seconds */
6:move.w   ticks(pc), d1
7:cmp.w    ticks(pc), d1
  beq      7b
  dbra     d0, 6b
2:btst     #GA_BIT_RETURN_2M, GA_REG_MEMMODE+1
  beq      2b

  DISABLE_INTERRUPTS
  lea      0x200000, a0
  lea      0xFFFF8000, a1
  move.w   #0x7000 / 4 - 1, d0
1:move.l   (a0)+, (a1)+
  dbra     d0, 1b
  jmp      0xFFFF8000

colours:   /* blue: sub CPU not started; purple: reading the file list; light blue: SUB.BIN; yellow: GAME.BIN; green: done. Grey: a read failed.
              No red: the discs before build 3 had it, so red means an old one is running */
  .word    0x800, 0x808, 0xA60, 0x088, 0x080, 0x080, 0x080, 0x080
  .word    0x444, 0x444, 0x444, 0x444, 0x444, 0x444, 0x444, 0x444

vblank:
  bset     #GA_BIT_RAISE_INT2, GA_REG_RESET   /* the CD BIOS and the file loader need this */
  addq.w   #1, ticks
  rte
ticks:     .word 0

screen_on:                               /* a plain text screen, with the BIOS's font at its ASCII codes */
  lea      registers(pc), a0
  lea      0xC00004, a1
  moveq    #(registers_end - registers) / 2 - 1, d0
1:move.w   (a0)+, (a1)
  dbra     d0, 1b
  move.l   #0x40000000, (a1)
  move.w   #0x3FFF, d0
2:move.l   #0, 0xC00000
  dbra     d0, 2b
  move.l   #0x40000010, (a1)             /* vertical scroll */
  move.l   #0, 0xC00000
  move.l   #0xC0020000, (a1)
  move.w   #0xEEE, 0xC00000
  move.l   #0x44000000, d0
  move.l   #0x00011011, d1
  jsr      BIOS_LOAD_FONT
  lea      build(pc), a0
  move.l   #0x40840003, d0
  bsr      print
  move.w   #0x8164, 0xC00004             /* display on */
  rts

print:                                   /* a0 = text, d0 = where, as a VDP command */
  move.l   d0, 0xC00004
3:moveq    #0, d0
  move.b   (a0)+, d0
  beq      4f
  move.w   d0, 0xC00000
  bra      3b
4:rts
registers: .word 0x8004, 0x8230, 0x8300, 0x8407, 0x857E, 0x8B00, 0x8C81, 0x8D3E, 0x8F02, 0x9001, 0x9100, 0x9200
registers_end:
build:     .asciz "MEGA RALLY BUILD @BUILD@"          /* tools/build.sh puts in the number from disc/version.txt */
title:     .asciz "DISC READ PROBLEM - PHOTO PLEASE"
.align 2

report_line:                             /* d5 = the line we've asked for. When it comes, show it, and ask for the next */
  move.w   d5, d0
  or.w     #0x80, d0
  cmp.w    GA_REG_COMSTAT0+4, d0
  bne      3f
  moveq    #0, d0                        /* two rows each, from row 6 of the plane at 0xC000 */
  move.w   d5, d0
  lsl.w    #8, d0
  add.w    #0x4304, d0
  swap     d0
  move.w   #3, d0
  move.l   d0, 0xC00004
  move.w   d5, d1
  add.w    #'A', d1
  move.w   d1, 0xC00000
  lea      GA_REG_COMSTAT0+6, a0
  moveq    #4, d3
1:move.w   #' ', 0xC00000
  move.w   (a0)+, d1
  moveq    #3, d2
2:rol.w    #4, d1
  moveq    #15, d0
  and.w    d1, d0
  move.b   digits(pc,d0.w), d0
  move.w   d0, 0xC00000
  dbra     d2, 2b
  dbra     d3, 1b
  addq.w   #1, d5
  and.w    #7, d5
  move.w   d5, GA_REG_COMCMD0
3:rts
digits:    .ascii "0123456789ABCDEF"
